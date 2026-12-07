/*
 * Engine-vs-engine games with an in-process referee.
 *
 * The referee is the core of the selected variant. The players are UCI
 * processes, so two builds (an old and a new evaluation) can play each other,
 * or one build can play itself from an unbalanced position.
 *
 * Games come in pairs. Both games start from the same random opening: a few
 * random quiet moves from the start FEN.
 *   - Different engines (A/B): the engines swap colours.
 *   - Same engine (imbalance): the second game starts from the colour-mirrored
 *     position, so the extra piece changes sides.
 *
 * One line per game on stdout:
 *   game <n> <A-score> <plies> <reason>
 * A-score is 1, 0.5 or 0 for engine A (A/B) or for the side that had White's
 * army in the given FEN (imbalance). With --positions FILE, quiet positions
 * are written as "<fen>|<white score>" for Texel tuning.
 *
 *   bin/match-<variant> --a ENGINE [--b ENGINE] [--fen FEN] [--pairs 50]
 *       [--depth 4] [--random 6] [--seed 1] [--positions FILE]
 */
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "board.h"
#include "engine.h"
#include "fen.h"
#include "geometry.h"
#include "movegen.h"
#include "notation.h"
#include "variant.h"

#define MAX_PLIES 400
#define RESIGN_CP 1000
#define RESIGN_MOVES 4
#define DRAW_CP 20
#define DRAW_PLIES 40
#define DRAW_AFTER 120

typedef struct {
    pid_t pid;
    FILE *in;
    FILE *out;
} Engine;

static uint64_t rng;

static uint64_t nextRandom(void) {
    uint64_t z = (rng += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

static bool engineStart(Engine *e, const char *path) {
    int toChild[2], fromChild[2];
    if (pipe(toChild) || pipe(fromChild)) return false;
    e->pid = fork();
    if (e->pid < 0) return false;
    if (e->pid == 0) {
        dup2(toChild[0], 0);
        dup2(fromChild[1], 1);
        close(toChild[1]);
        close(fromChild[0]);
        execl(path, path, (char *)NULL);
        _exit(127);
    }
    close(toChild[0]);
    close(fromChild[1]);
    e->in = fdopen(toChild[1], "w");
    e->out = fdopen(fromChild[0], "r");
    return e->in && e->out;
}

static void engineSend(Engine *e, const char *format, ...) {
    va_list args;
    va_start(args, format);
    vfprintf(e->in, format, args);
    va_end(args);
    fputc('\n', e->in);
    fflush(e->in);
}

static void engineStop(Engine *e) {
    engineSend(e, "quit");
    fclose(e->in);
    fclose(e->out);
    waitpid(e->pid, NULL, 0);
}

/* Sends the game so far, searches, and returns the move and its score (side
 * to move). Returns false if the engine gives no legal move. */
static bool engineMove(Engine *e, const char *startFen, const char *moves, int depth,
                       const Board *board, Move *move, int *score) {
    engineSend(e, "position fen %s%s%s", startFen, moves[0] ? " moves " : "", moves);
    engineSend(e, "go depth %d", depth);
    char line[8192];
    *score = 0;
    while (fgets(line, sizeof(line), e->out)) {
        char *cp = strstr(line, "score cp ");
        if (cp) *score = atoi(cp + 9);
        char *mate = strstr(line, "score mate ");
        if (mate) *score = atoi(mate + 11) > 0 ? 30000 : -30000;
        if (strncmp(line, "bestmove ", 9) == 0) {
            char *text = line + 9;
            text[strcspn(text, " \r\n")] = '\0';
            return parseUciMove(board, text, move);
        }
    }
    return false;
}

/* Rank flip plus colour swap: the same position with the armies exchanged. */
static Board mirrorBoard(const Board *board) {
    Board mirror;
    boardClear(&mirror);
    for (int sq = 0; sq < NUM_SQUARES; sq++) {
        int code = board->squares[sq];
        if (code == SQUARE_EMPTY) continue;
        int to = fileRankSquare(squareFile(sq), BOARD_RANKS - 1 - squareRank(sq));
        mirror.squares[to] = (uint8_t)pieceCode(opponent(pieceCodeColor(code)),
                                                pieceCodeType(code));
    }
    mirror.turn = (uint8_t)opponent(board->turn);
    mirror.castling = (uint16_t)(((board->castling & (CASTLE_WK | CASTLE_WQ)) << 2)
                                 | ((board->castling & (CASTLE_BK | CASTLE_BQ)) >> 2));
    mirror.halfmoves = board->halfmoves;
    boardRecompute(&mirror);
    return mirror;
}

static bool quietMove(const Move *move) {
    return move->captured == PIECE_NONE && move->promotion == PIECE_NONE
        && !(move->flags & (MOVE_ENPASSANT | MOVE_DROP | MOVE_LAUNCH));
}

/* Random quiet moves from `start`. Returns false if the line ends early. */
static bool randomOpening(const Board *start, int plies, Board *out) {
    Board board = *start;
    for (int ply = 0; ply < plies; ply++) {
        Move moves[MAX_MOVES], quiet[MAX_MOVES];
        int count = generateLegalMoves(&board, moves, MAX_MOVES);
        if (gameStatus(&board, count) != GAME_ON) return false;
        int quietCount = 0;
        for (int i = 0; i < count; i++)
            if (quietMove(&moves[i])) quiet[quietCount++] = moves[i];
        if (quietCount == 0) return false;
        makeMove(&board, &quiet[nextRandom() % (uint64_t)quietCount]);
    }
    *out = board;
    return true;
}

typedef struct {
    double whiteScore;
    int plies;
    const char *reason;
} GameResult;

static GameResult playGame(Engine *white, Engine *black, const Board *start, int depth,
                           FILE *positions) {
    char startFen[FEN_MAX];
    boardToFen(start, startFen, sizeof(startFen));
    Board board = *start;

    static char moves[MAX_PLIES * 24];
    moves[0] = '\0';
    size_t used = 0;
    uint64_t hashes[MAX_PLIES + 1];
    int resignStreak[2] = { 0, 0 };
    int drawStreak = 0;

    static char recorded[MAX_PLIES][FEN_MAX];
    int recordedCount = 0;

    engineSend(white, "ucinewgame");
    if (black != white) engineSend(black, "ucinewgame");

    GameResult result = { 0.5, 0, "max-plies" };
    for (int ply = 0; ply < MAX_PLIES; ply++) {
        hashes[ply] = board.hash;
        Move legal[MAX_MOVES];
        int count = generateLegalMoves(&board, legal, MAX_MOVES);
        int status = gameStatus(&board, count);
        if (status != GAME_ON) {
            result.whiteScore = status == WHITE_WIN ? 1.0 : (status == BLACK_WIN ? 0.0 : 0.5);
            result.reason = status == GAME_DRAW ? "draw" : "mate";
            result.plies = ply;
            break;
        }
        int seen = 0;
        for (int i = ply - 2; i >= 0; i -= 2)
            if (hashes[i] == board.hash) seen++;
        if (seen >= 2) {
            result = (GameResult){ 0.5, ply, "repetition" };
            break;
        }

        Engine *mover = board.turn == WHITE ? white : black;
        Move move;
        int score;
        if (!engineMove(mover, startFen, moves, depth, &board, &move, &score)) {
            result = (GameResult){ board.turn == WHITE ? 0.0 : 1.0, ply, "no-move" };
            break;
        }

        /* Quiet positions for Texel tuning: not in check, quiet best move. */
        if (positions && recordedCount < MAX_PLIES && !inCheck(&board, board.turn)
            && quietMove(&move))
            boardToFen(&board, recorded[recordedCount++], FEN_MAX);

        resignStreak[board.turn] = score <= -RESIGN_CP ? resignStreak[board.turn] + 1 : 0;
        if (resignStreak[board.turn] >= RESIGN_MOVES) {
            result = (GameResult){ board.turn == WHITE ? 0.0 : 1.0, ply, "resign" };
            break;
        }
        drawStreak = (score > -DRAW_CP && score < DRAW_CP) ? drawStreak + 1 : 0;
        if (ply >= DRAW_AFTER && drawStreak >= DRAW_PLIES) {
            result = (GameResult){ 0.5, ply, "draw-adjudicated" };
            break;
        }

        char text[32];
        moveToUci(&move, text, sizeof(text));
        used += (size_t)snprintf(moves + used, sizeof(moves) - used, "%s%s",
                                 used ? " " : "", text);
        makeMove(&board, &move);
        result.plies = ply + 1;
    }

    if (positions)
        for (int i = 0; i < recordedCount; i++)
            fprintf(positions, "%s|%.1f\n", recorded[i], result.whiteScore);
    return result;
}

static const char *argValue(int argc, char **argv, const char *name, const char *fallback) {
    for (int i = 1; i + 1 < argc; i++)
        if (strcmp(argv[i], name) == 0) return argv[i + 1];
    return fallback;
}

int main(int argc, char **argv) {
    const char *pathA = argValue(argc, argv, "--a", NULL);
    const char *pathB = argValue(argc, argv, "--b", NULL);
    const char *fen = argValue(argc, argv, "--fen", NULL);
    int pairs = atoi(argValue(argc, argv, "--pairs", "50"));
    int depth = atoi(argValue(argc, argv, "--depth", "4"));
    int randomPlies = atoi(argValue(argc, argv, "--random", "6"));
    rng = strtoull(argValue(argc, argv, "--seed", "1"), NULL, 10);
    const char *positionsPath = argValue(argc, argv, "--positions", NULL);
    if (!pathA) {
        fprintf(stderr, "usage: %s --a ENGINE [--b ENGINE] [--fen FEN] ...\n", argv[0]);
        return 2;
    }

    signal(SIGPIPE, SIG_IGN);
    engineInit();
    Board start = fen ? boardFromFen(fen) : boardFromFen(VARIANT.startFen);
    bool imbalance = pathB == NULL;
    FILE *positions = positionsPath ? fopen(positionsPath, "a") : NULL;

    Engine a, b;
    if (!engineStart(&a, pathA)) return 1;
    if (!imbalance && !engineStart(&b, pathB)) return 1;

    double total = 0;
    int games = 0;
    for (int pair = 0; pair < pairs; pair++) {
        Board opening;
        while (!randomOpening(&start, randomPlies, &opening)) {}

        for (int leg = 0; leg < 2; leg++) {
            GameResult r;
            double score;
            if (imbalance) {
                Board from = leg == 0 ? opening : mirrorBoard(&opening);
                r = playGame(&a, &a, &from, depth, positions);
                score = leg == 0 ? r.whiteScore : 1.0 - r.whiteScore;
            } else {
                r = leg == 0 ? playGame(&a, &b, &opening, depth, positions)
                             : playGame(&b, &a, &opening, depth, positions);
                score = leg == 0 ? r.whiteScore : 1.0 - r.whiteScore;
            }
            total += score;
            games++;
            printf("game %d %.1f %d %s\n", games, score, r.plies, r.reason);
            fflush(stdout);
        }
    }
    printf("total %.1f / %d\n", total, games);

    if (positions) fclose(positions);
    engineStop(&a);
    if (!imbalance) engineStop(&b);
    engineShutdown();
    return 0;
}
