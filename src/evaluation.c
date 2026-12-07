#include <stdlib.h>

#include "board.h"
#include "evaluation.h"
#include "geometry.h"
#include "variant.h"

/*
 * Positional scores are generated, not hand-written.
 *
 * A fixed 8x8 piece-square table does not exist for a 10x10 board, and a 6x6
 * table is not a crop of it. Every piece other than pawns and kings gets a
 * table from its expected mobility: the number of moves it has from a square
 * when every other square is occupied with probability PST_DENSITY, half by
 * each side. The score of a square is
 *
 *     PST_CP_PER_MOVE * (mobility on the square - mean mobility on the board)
 *
 * so a knight loses most in a corner and gains in the centre, a rook gains a
 * little from open central lines, and a falcon, which moves differently for
 * each colour, gets a different table per colour. The formula reads only the
 * PieceSpec and the board shape, so a new piece gets a table with no new
 * code. A move is worth the same to every piece; the value of the piece does
 * not scale its table.
 *
 * Pawns score their progress to promotion, cubed, so a first step is worth
 * little and the last ones a lot, plus a small centre term. Kings keep a
 * back-rank score.
 */

#ifndef PST_DENSITY
#define PST_DENSITY 0.35
#endif
#ifndef PST_CP_PER_MOVE
#define PST_CP_PER_MOVE 8
#endif
#define PAWN_PROMOTION_BONUS 100

static int16_t PST[2][PIECE_TYPE_COUNT][NUM_SQUARES];

static int centerScore(int file, int rank) {
    int df = abs(2 * file - (BOARD_FILES - 1));
    int dr = abs(2 * rank - (BOARD_RANKS - 1));
    int span = (BOARD_FILES - 1) + (BOARD_RANKS - 1);
    if (span == 0) return 100;
    return 100 - ((df + dr) * 100) / span;
}

static int relativeRank(int color, int rank) {
    return color == WHITE ? rank : (BOARD_RANKS - 1 - rank);
}

/* Expected moves along one line of `len` squares: square k is reached when
 * the k-1 squares before it are empty, and it is a legal destination when it
 * is empty or holds an enemy piece. */
static double lineMobility(int len, double density) {
    double empty = 1.0 - density, open = 1.0, sum = 0.0;
    for (int k = 0; k < len; k++) {
        sum += open * (1.0 - density / 2.0);
        open *= empty;
    }
    return sum;
}

/* Number of steps of (df, dr) from sq before leaving the board. */
static int stepsToEdge(int sq, int df, int dr, int limit) {
    int steps = 0;
    for (int next = stepSquare(sq, df, dr); next != SQ_NONE && steps < limit;
         next = stepSquare(next, df, dr))
        steps++;
    return steps;
}

static double componentMobility(const PieceMoveSpec *c, int color, int sq, double density) {
    double empty = 1.0 - density;
    double target = 1.0 - density / 2.0;
    double sum = 0.0;

    switch (c->movement) {
        case MOVEMENT_LEAPER:
        case MOVEMENT_KING:
            return bbPopcount(leaperAttacks(c->leapGroup, sq)) * target;

        case MOVEMENT_RIDER:
        case MOVEMENT_DIRECTIONAL_RIDER: {
            uint16_t mask = c->movement == MOVEMENT_RIDER
                ? c->rayMask : (uint16_t)(c->forwardMask[color] | c->backwardMask[color]);
            for (int d = 0; d < rayGroupDirCount(c->rayGroup); d++) {
                if (!(mask & (1u << d))) continue;
                int len = rayAt(c->rayGroup, sq, d)->len;
                if (c->maxRange && len > c->maxRange) len = c->maxRange;
                sum += lineMobility(len, density);
            }
            return sum;
        }

        case MOVEMENT_CANNON:
            /* Quiet moves before the screen, then one capture after it. */
            for (int d = 0; d < rayGroupDirCount(c->rayGroup); d++) {
                if (!(c->rayMask & (1u << d))) continue;
                int len = rayAt(c->rayGroup, sq, d)->len;
                double open = 1.0;
                for (int k = 0; k < len; k++) {
                    sum += open * empty;
                    double beyond = 1.0;
                    for (int m = k + 1; m < len; m++) {
                        sum += open * density * beyond * density / 2.0;
                        beyond *= empty;
                    }
                    open *= empty;
                }
            }
            return sum;

        case MOVEMENT_GRASSHOPPER:
            /* A hurdle at k, then the next square must be free or an enemy. */
            for (int d = 0; d < rayGroupDirCount(c->rayGroup); d++) {
                if (!(c->rayMask & (1u << d))) continue;
                int len = rayAt(c->rayGroup, sq, d)->len;
                double open = 1.0;
                for (int k = 0; k + 1 < len; k++) {
                    sum += open * density * target;
                    open *= empty;
                }
            }
            return sum;

        case MOVEMENT_NIGHTRIDER: {
            const LeapGroupDef *group = &VARIANT.leapGroups[c->leapGroup];
            for (int i = 0; i < group->count; i++)
                sum += lineMobility(stepsToEdge(sq, group->deltas[i][0],
                                                group->deltas[i][1], NUM_SQUARES),
                                    density);
            return sum;
        }

        case MOVEMENT_PAWN:
        case MOVEMENT_BEROLINA_PAWN:
        case MOVEMENT_SERGEANT_PAWN: {
            const PawnRules *rules = c->movement == MOVEMENT_BEROLINA_PAWN
                ? &VARIANT.berolinaPawns
                : (c->movement == MOVEMENT_SERGEANT_PAWN
                    ? &VARIANT.sergeantPawns : &VARIANT.pawns);
            for (int p = 0; p < rules->pushCount[color]; p++)
                if (stepDirection(sq, rules->pushDir[color][p]) != SQ_NONE) sum += empty;
            for (int p = 0; p < rules->captureCount[color]; p++)
                if (stepDirection(sq, rules->captureDir[color][p]) != SQ_NONE)
                    sum += density / 2.0;
            return sum;
        }

        default:
            return 0.0;
    }
}

double expectedMobility(int type, int color, int sq, double density) {
    const PieceSpec *spec = pieceSpec(type);
    if (!spec->present) return 0.0;
    PieceMoveSpec primary = {
        .movement = spec->movement,
        .leapGroup = spec->leapGroup,
        .rayGroup = spec->rayGroup,
        .rayMask = spec->rayMask,
        .maxRange = spec->maxRange,
        .forwardMask = { spec->forwardMask[0], spec->forwardMask[1] },
        .backwardMask = { spec->backwardMask[0], spec->backwardMask[1] },
    };
    /* Components of the variants never share a destination, so their
     * expectations add. */
    double sum = componentMobility(&primary, color, sq, density);
    for (int i = 0; i < spec->extraMoveCount; i++)
        sum += componentMobility(&spec->extraMoves[i], color, sq, density);
    return sum;
}

double meanMobility(int type, int color, double density) {
    double sum = 0.0;
    for (int sq = 0; sq < NUM_SQUARES; sq++) sum += expectedMobility(type, color, sq, density);
    return sum / NUM_SQUARES;
}

static bool pawnLike(int movement) {
    return movement == MOVEMENT_PAWN || movement == MOVEMENT_BEROLINA_PAWN
        || movement == MOVEMENT_SERGEANT_PAWN;
}

static void fillPieceTable(int type) {
    for (int color = 0; color < 2; color++) {
        double mean = meanMobility(type, color, PST_DENSITY);
        for (int sq = 0; sq < NUM_SQUARES; sq++) {
            double bonus = PST_CP_PER_MOVE
                * (expectedMobility(type, color, sq, PST_DENSITY) - mean);
            PST[color][type][sq] = (int16_t)(bonus + (bonus >= 0 ? 0.5 : -0.5));
        }
    }
}

/* Progress from the start rank to the promotion rank, cubed. Pawns that never
 * promote (sergeants) use the far rank. */
static int pawnScore(const PawnRules *rules, int color, int sq) {
    int rank = squareRank(sq);
    int start = rules->startRank[color];
    int goal = rules->promotionRank[color];
    if (goal < 0) goal = color == WHITE ? BOARD_RANKS - 1 : 0;
    double progress = goal == start ? 0.0 : (double)(rank - start) / (double)(goal - start);
    if (progress < 0.0) progress = 0.0;
    double advance = PAWN_PROMOTION_BONUS * progress * progress * progress;
    return (int)(advance + 0.5) + centerScore(squareFile(sq), rank) / 10;
}

static int kingScore(int color, int sq) {
    int rel = relativeRank(color, squareRank(sq));
    int safety = rel == 0 ? 14 : (rel == 1 ? 7 : 0);
    return safety - centerScore(squareFile(sq), squareRank(sq)) * 5 / 100;
}

/* Tools and the UCI "Value_<letter>" option can replace a piece's value
 * without a rebuild; 0 means "use the PieceSpec value". */
static int valueOverride[PIECE_TYPE_COUNT];

void setPieceValue(int type, int value) {
    if (type >= 0 && type < PIECE_TYPE_COUNT) valueOverride[type] = value;
}

int pieceValue(int type) {
    if (type < 0 || type >= PIECE_TYPE_COUNT) return 0;
    if (valueOverride[type] > 0) return valueOverride[type];
    return pieceSpec(type)->value;
}

int pieceSquareScore(int type, int color, int sq) {
    return PST[color][type][sq];
}

void initEvaluation(void) {
    for (int type = 0; type < PIECE_TYPE_COUNT; type++) {
        const PieceSpec *spec = pieceSpec(type);
        if (!spec->present) continue;

        if (type == PIECE_KING) {
            for (int color = 0; color < 2; color++)
                for (int sq = 0; sq < NUM_SQUARES; sq++)
                    PST[color][type][sq] = (int16_t)kingScore(color, sq);
        } else if (pawnLike(spec->movement)) {
            const PawnRules *rules = spec->movement == MOVEMENT_BEROLINA_PAWN
                ? &VARIANT.berolinaPawns
                : (spec->movement == MOVEMENT_SERGEANT_PAWN
                    ? &VARIANT.sergeantPawns : &VARIANT.pawns);
            for (int color = 0; color < 2; color++)
                for (int sq = 0; sq < NUM_SQUARES; sq++)
                    PST[color][type][sq] = (int16_t)pawnScore(rules, color, sq);
        } else {
            fillPieceTable(type);
        }
    }
}

/* Pawn structure: doubled and isolated pawns. Applies to every pawn-like
 * piece (pawn, Berolina pawn, sergeant). Cheskers "pawns" are checker men, so
 * the variant skips it. */
static int pawnStructureScore(const Board *board, int color) {
    if (VARIANT.rules.cheskers) return 0;

    int onFile[BOARD_FILES];
    for (int f = 0; f < BOARD_FILES; f++) onFile[f] = 0;

    for (int sq = 0; sq < NUM_SQUARES; sq++) {
        uint8_t code = board->squares[sq];
        if (code == SQUARE_EMPTY || pieceCodeColor(code) != color) continue;
        if (!pawnLike(pieceSpec(pieceCodeType(code))->movement)) continue;
        onFile[squareFile(sq)]++;
    }

    int score = 0;
    for (int f = 0; f < BOARD_FILES; f++) {
        if (onFile[f] == 0) continue;
        if (onFile[f] > 1) score -= (onFile[f] - 1) * 8;
        int left = f > 0 ? onFile[f - 1] : 0;
        int right = f + 1 < BOARD_FILES ? onFile[f + 1] : 0;
        if (left == 0 && right == 0) score -= onFile[f] * 8;
    }
    return score;
}

/* King safety by pawn shield: -8 for each of the three files around the king
 * without a friendly pawn one or two steps in front of it. Skipped when the
 * side has no king or no pawns. */
static int kingShieldScore(const Board *board, int color) {
    if (VARIANT.rules.cheskers) return 0;
    int king = board->kingSquare[color][0];
    if (king == SQ_NONE) return 0;

    const PawnRules *rules = &VARIANT.pawns;
    if (rules->pushCount[color] == 0) return 0;
    const int8_t *push = VARIANT.directions.deltas[rules->pushDir[color][0]];

    int kingFile = squareFile(king);
    int score = 0;
    for (int df = -1; df <= 1; df++) {
        int file = kingFile + df;
        if (file < 0 || file >= BOARD_FILES) continue;
        bool covered = false;
        for (int step = 1; step <= 2 && !covered; step++) {
            int r = squareRank(king) + push[1] * step;
            int f = file + push[0] * step;
            int target = fileRankSquare(f, r);
            if (target == SQ_NONE) continue;
            uint8_t code = board->squares[target];
            if (code != SQUARE_EMPTY && pieceCodeColor(code) == color
                && pawnLike(pieceSpec(pieceCodeType(code))->movement))
                covered = true;
        }
        if (!covered) score -= 8;
    }
    return score;
}

/* Development: a minor piece still behind the pawn rank costs 6 cp, so an
 * opening pawn push is not always the best move. The pawn start rank is the
 * army's home line: in standard chess the pieces start one rank behind it, and
 * in Grand and Shako the army stands on rank 2 with the pawns on rank 3. */
static int undevelopedScore(const Board *board, int color) {
    /* The pawn line that defines the army's home rank. Berolina pawns replace
     * pawns entirely, so VARIANT.pawns is unset in that build. */
    const PawnRules *rules = &VARIANT.pawns;
    if (!piecePresent(PIECE_PAWN)) {
        if (piecePresent(PIECE_BEROLINA)) rules = &VARIANT.berolinaPawns;
        else if (piecePresent(PIECE_SERGEANT)) rules = &VARIANT.sergeantPawns;
    }
    int pawnRank = rules->startRank[color];
    if (pawnRank < 0) return 0;
    int pawnRel = color == WHITE ? pawnRank : BOARD_RANKS - 1 - pawnRank;
    int home = pawnRel > 0 ? pawnRel - 1 : 0;

    int score = 0;
    for (int type = 0; type < PIECE_TYPE_COUNT; type++) {
        switch (type) {
            case PIECE_KNIGHT:
            case PIECE_BISHOP:
            case PIECE_CHANCELLOR:
            case PIECE_ARCHBISHOP:
            case PIECE_AMAZON:
                break;
            default:
                continue;
        }
        Bitboard pieces = board->pieces[color][type];
        while (!bbIsEmpty(pieces)) {
            int sq = bbLsb(pieces);
            bbClearBit(&pieces, sq);
            int rel = color == WHITE ? squareRank(sq) : BOARD_RANKS - 1 - squareRank(sq);
            if (rel < home) score -= 6;
        }
    }
    return score;
}

int evaluateWhite(const Board *board) {
    int score = 0;

    for (int sq = 0; sq < NUM_SQUARES; sq++) {
        uint8_t code = board->squares[sq];
        if (code == SQUARE_EMPTY) continue;

        int color = pieceCodeColor(code);
        int type = pieceCodeType(code);
        /* A royal piece is never traded, so it has no material value. Kings
         * cancel in normal play; skipping them keeps kingless Horde
         * positions from looking 20,000 cp down, and the maharajah's
         * side from looking 20,000 cp up. */
        int value = (pieceIsRoyal(type) ? 0 : pieceValue(type)) + PST[color][type][sq];
        score += color == WHITE ? value : -value;
    }

    for (int color = 0; color < 2; color++) {
        int term = pawnStructureScore(board, color)
                 + kingShieldScore(board, color)
                 + undevelopedScore(board, color);
        score += color == WHITE ? term : -term;
    }

    return score;
}
