#include <string.h>
#include <time.h>

#include "board.h"
#include "evaluation.h"
#include "movegen.h"
#include "search.h"
#include "tt.h"

#define INF_SCORE 1000000
#define MAX_QUIESCENCE_PLY 8
#define TIME_CHECK_INTERVAL 2048
#define DEFAULT_DEPTH 6
#define MAX_GAME_PLY 512

typedef struct {
    uint64_t nodes;
    int maxDepth;
    long long deadlineMs; /* 0 = no deadline */
    bool aborted;

    Move killers[MAX_SEARCH_DEPTH][2];
    int history[2][NUM_SQUARES];

    /* Hashes of the positions on the current search line, for repetition
     * detection. Only even distances back can repeat (same side to move). */
    uint64_t path[MAX_GAME_PLY];
    int pathLen;

    /* Positions from the game before the root. Two previous occurrences make
     * the current node the third, which is a draw. */
    const uint64_t *historyHashes;
    int historyCount;
    uint64_t historyKey; /* keeps history-dependent TT scores apart */

    Move rootBest;
    bool haveRootBest;
} SearchContext;

static long long nowMs(void) {
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
}

static bool sameMove(const Move *a, const Move *b) {
    return a->from == b->from && a->to == b->to
        && a->promotion == b->promotion;
}

/* The current node is the third occurrence when the hash already appeared
 * twice before the search root. */
static bool repeatedInHistory(const SearchContext *ctx, uint64_t hash) {
    int seen = 0;
    for (int i = 0; i < ctx->historyCount; i++) {
        if (ctx->historyHashes[i] == hash && ++seen >= 2) return true;
    }
    return false;
}

/* History-dependent scores must not be read back under a different history.
 * Empty history keeps the old key (0), so normal searches still share entries. */
static uint64_t historySignature(const uint64_t *hashes, int count) {
    uint64_t key = 0x9E3779B97F4A7C15ULL;
    for (int i = 0; i < count; i++) {
        key ^= hashes[i] + 0x9E3779B97F4A7C15ULL + (key << 6) + (key >> 2);
    }
    return count ? key : 0;
}

static bool checkTime(SearchContext *ctx) {
    if (ctx->aborted) return true;
    if (!ctx->deadlineMs) return false;
    if ((ctx->nodes & (TIME_CHECK_INTERVAL - 1)) != 0) return false;
    if (nowMs() < ctx->deadlineMs) return false;
    ctx->aborted = true;
    return true;
}

/* Mate scores are stored relative to the storing node, not the root. */
static int evalToTT(int eval, int ply) {
    if (eval > MATE_BOUND) return eval + ply;
    if (eval < -MATE_BOUND) return eval - ply;
    return eval;
}

static int evalFromTT(int eval, int ply) {
    if (eval > MATE_BOUND) return eval - ply;
    if (eval < -MATE_BOUND) return eval + ply;
    return eval;
}

static void recordKiller(SearchContext *ctx, int ply, const Move *move) {
    if (ply < 0 || ply >= MAX_SEARCH_DEPTH) return;
    ctx->killers[ply][1] = ctx->killers[ply][0];
    ctx->killers[ply][0] = *move;
}

static int scoreMove(const SearchContext *ctx, const Board *board,
                     const Move *move, const Move *ttMove, int ply) {
    if (ttMove && sameMove(move, ttMove)) return 1 << 30;

    int score = 0;

    if (move->promotion != PIECE_NONE)
        score += 6000 + pieceValue(move->promotion);

    if (move->captured != PIECE_NONE)
        score += 10000 + pieceValue(move->captured) * 10
               - pieceValue(move->piece) / 10;

    if (move->flags & MOVE_CASTLE) score += 500;

    if (ply >= 0 && ply < MAX_SEARCH_DEPTH) {
        if (sameMove(move, &ctx->killers[ply][0])) score += 5000;
        else if (sameMove(move, &ctx->killers[ply][1])) score += 4900;
    }

    score += ctx->history[board->turn][move->from];
    return score;
}

static void orderMoves(const SearchContext *ctx, const Board *board,
                       Move *moves, int count, const Move *ttMove, int ply) {
    int scores[MAX_MOVES];
    for (int i = 0; i < count; i++)
        scores[i] = scoreMove(ctx, board, &moves[i], ttMove, ply);

    /* Selection sort: only the front is consumed before a cutoff in practice. */
    for (int i = 0; i < count - 1; i++) {
        int best = i;
        for (int j = i + 1; j < count; j++)
            if (scores[j] > scores[best]) best = j;

        if (best != i) {
            Move tmpMove = moves[i];
            moves[i] = moves[best];
            moves[best] = tmpMove;

            int tmpScore = scores[i];
            scores[i] = scores[best];
            scores[best] = tmpScore;
        }
    }
}

static int quiescence(Board board, int qply, int ply, int alpha, int beta,
                      SearchContext *ctx) {
    ctx->nodes++;
    if (checkTime(ctx)) return 0;

    if (board.halfmoves >= 100) return 0;

    bool inCheckNow = inCheck(&board, board.turn);
    int standPat = inCheckNow ? -MATE_SCORE + ply : evaluateSideToMove(&board);

    if (!inCheckNow) {
        if (standPat >= beta) return standPat;
        if (standPat > alpha) alpha = standPat;
    }

    if (qply >= MAX_QUIESCENCE_PLY) return inCheckNow ? -MATE_SCORE + ply : standPat;

    Move moves[MAX_MOVES];
    int count = inCheckNow
        ? generateLegalMoves(&board, moves, MAX_MOVES)
        : generateCaptureMoves(&board, moves, MAX_MOVES);

    if (count == 0) return inCheckNow ? -MATE_SCORE + ply : standPat;

    orderMoves(ctx, &board, moves, count, NULL, -1);

    int best = inCheckNow ? -MATE_SCORE + ply : standPat;

    for (int i = 0; i < count; i++) {
        Board child = board;
        makeMove(&child, &moves[i]);
        int score = -quiescence(child, qply + 1, ply + 1, -beta, -alpha, ctx);

        if (ctx->aborted) return 0;
        if (score > best) best = score;
        if (best > alpha) alpha = best;
        if (alpha >= beta) break;
    }

    return best;
}

static int negamax(Board board, int depth, int ply, int alpha, int beta,
                   SearchContext *ctx) {
    ctx->nodes++;
    if (checkTime(ctx)) return 0;

    if (board.halfmoves >= 100) return 0;

    /* Repetition inside the search line is a draw. Checking only every other
     * entry is enough because the side to move must match. */
    for (int i = ctx->pathLen - 4; i >= 0; i -= 2)
        if (ctx->path[i] == board.hash) return 0;

    /* A third occurrence in the real game is also a draw. The root itself is
     * left alone so a stored draw can still return a move. */
    if (ply > 0 && repeatedInHistory(ctx, board.hash)) return 0;

    int originalAlpha = alpha;
    int originalBeta = beta;
    uint64_t ttKey = board.hash ^ ctx->historyKey;

    TTEntry entry;
    bool haveEntry = ttProbe(ttKey, &entry);

    if (ply > 0 && haveEntry && entry.depth >= depth) {
        int ttEval = evalFromTT(entry.eval, ply);
        if (entry.flag == TT_EXACT) return ttEval;
        if (entry.flag == TT_LOWER && ttEval > alpha) alpha = ttEval;
        if (entry.flag == TT_UPPER && ttEval < beta) beta = ttEval;
        if (alpha >= beta) return ttEval;
    }

    if (depth <= 0) return quiescence(board, 0, ply, alpha, beta, ctx);

    Move moves[MAX_MOVES];
    int count = generateLegalMoves(&board, moves, MAX_MOVES);

    int status = gameStatus(&board, count);
    if (status != GAME_ON) {
        if (status == GAME_DRAW) return 0;
        bool moverWins = (status == WHITE_WIN) == (board.turn == WHITE);
        return moverWins ? MATE_SCORE - ply : -MATE_SCORE + ply;
    }

    orderMoves(ctx, &board, moves, count, haveEntry ? &entry.best : NULL, ply);

    int best = -INF_SCORE;
    Move bestMove = moves[0];

    for (int i = 0; i < count; i++) {
        Board child = board;
        makeMove(&child, &moves[i]);

        int pathSlot = ctx->pathLen;
        if (ctx->pathLen < MAX_GAME_PLY) ctx->path[ctx->pathLen++] = board.hash;

        int score;
        if (i == 0) {
            score = -negamax(child, depth - 1, ply + 1, -beta, -alpha, ctx);
        } else {
            score = -negamax(child, depth - 1, ply + 1, -alpha - 1, -alpha, ctx);
            if (score > alpha && score < beta)
                score = -negamax(child, depth - 1, ply + 1, -beta, -alpha, ctx);
        }

        ctx->pathLen = pathSlot;

        if (ctx->aborted) return 0;

        if (score > best) {
            best = score;
            bestMove = moves[i];
            if (ply == 0) {
                ctx->rootBest = moves[i];
                ctx->haveRootBest = true;
            }
        }

        if (best > alpha) alpha = best;
        if (alpha >= beta) {
            bool quiet = moves[i].captured == PIECE_NONE
                      && moves[i].promotion == PIECE_NONE;
            if (quiet) {
                ctx->history[board.turn][moves[i].from] += depth * depth;
                recordKiller(ctx, ply, &moves[i]);
            }
            break;
        }
    }

    if (!ctx->aborted) {
        TTEntry stored;
        memset(&stored, 0, sizeof(stored));
        stored.key = ttKey;
        stored.depth = (int16_t)depth;
        stored.eval = evalToTT(best, ply);
        stored.flag = best <= originalAlpha ? TT_UPPER
                    : (best >= originalBeta ? TT_LOWER : TT_EXACT);
        stored.best = bestMove;
        ttStore(&stored);
    }

    return best;
}

static long long timeBudget(const Board *board, const SearchLimits *limits) {
    if (limits->movetimeMs > 0) return limits->movetimeMs;

    long long myTime = board->turn == WHITE ? limits->wtime : limits->btime;
    long long myInc = board->turn == WHITE ? limits->winc : limits->binc;
    if (myTime <= 0) return 0;

    long long budget;
    if (limits->movestogo > 0)
        budget = myTime / (limits->movestogo + 1) + myInc / 2;
    else
        budget = myTime / 30 + myInc / 2;

    if (budget < 5) budget = 5;
    if (budget > myTime - 50 && myTime > 100) budget = myTime - 50;
    return budget;
}

void searchPosition(const Board *board, const SearchLimits *limits,
                    SearchResult *out) {
    memset(out, 0, sizeof(*out));
    memset(&out->bestMove, 0, sizeof(out->bestMove));

    int maxDepth = limits->depth;
    if (maxDepth <= 0) maxDepth = DEFAULT_DEPTH;
    if (maxDepth > MAX_SEARCH_DEPTH) maxDepth = MAX_SEARCH_DEPTH;

    SearchContext ctx;
    memset(&ctx, 0, sizeof(ctx));
    memset(&ctx.rootBest, 0, sizeof(ctx.rootBest));
    ctx.historyHashes = limits->historyHashes;
    ctx.historyCount = limits->historyCount;
    ctx.historyKey = historySignature(limits->historyHashes, limits->historyCount);

    long long start = nowMs();
    long long budget = timeBudget(board, limits);
    ctx.deadlineMs = budget > 0 ? start + budget : 0;

    int completedEval = 0;
    int completedDepth = 0;
    Move completedBest;
    memset(&completedBest, 0, sizeof(completedBest));
    bool haveCompleted = false;

    long long savedDeadline = ctx.deadlineMs;

    for (int depth = 1; depth <= maxDepth; depth++) {
        ctx.maxDepth = depth;
        ctx.aborted = false;

        /* The first iteration is never abortable. Even a 1 ms budget must
         * produce one real legal move, not `bestmove 0000`. */
        ctx.deadlineMs = (depth == 1) ? 0 : savedDeadline;

        int eval = negamax(*board, depth, 0, -INF_SCORE, INF_SCORE, &ctx);

        if (ctx.aborted) break;

        completedEval = eval;
        completedDepth = depth;
        completedBest = ctx.rootBest;
        haveCompleted = true;
    }

    ctx.deadlineMs = savedDeadline;

    out->bestMove = completedBest;
    out->eval = completedEval;
    out->completedDepth = completedDepth;
    out->nodes = ctx.nodes;
    out->timeMs = nowMs() - start;
    out->haveMove = haveCompleted && ctx.haveRootBest;
}
