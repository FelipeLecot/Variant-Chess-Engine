#include <stdlib.h>

#include "evaluation.h"
#include "geometry.h"
#include "variant.h"

/*
 * Positional scores are generated, not hand-written.
 *
 * A fixed 8x8 piece-square table does not exist for a 10x10 board, and a 6x6
 * table is not a crop of it. Instead every piece gets a score derived from two
 * board-relative quantities:
 *
 *   - center proximity: Chebyshev-style distance from the board centre
 *   - relative rank: distance advanced from the piece's own back rank
 *
 * That formula is board-size independent, so Shako, 6x6, and future variants
 * all get sensible tables from the same code. Per-variant tuning can later
 * replace individual scores without touching the evaluation algorithm.
 */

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

static int positionalScore(int type, int color, int sq) {
    int file = squareFile(sq);
    int rank = squareRank(sq);
    int center = centerScore(file, rank);
    int rel = relativeRank(color, rank);

    switch (type) {
        case PIECE_PAWN:
            return rel * 6 + center / 10;

        case PIECE_KNIGHT:
            return center * 15 / 100;

        case PIECE_BISHOP:
            return center * 8 / 100;

        case PIECE_ROOK:
            /* Seventh-rank value scales with board height. */
            return center * 4 / 100 + (rel == BOARD_RANKS - 2 ? 8 : 0);

        case PIECE_QUEEN:
            return center * 4 / 100;

        case PIECE_KING: {
            int safety = rel == 0 ? 14 : (rel == 1 ? 7 : 0);
            return safety - center * 5 / 100;
        }

        case PIECE_CANNON:
            return center * 8 / 100;

        case PIECE_ELEPHANT:
            return center * 10 / 100;

        default:
            return 0;
    }
}

int pieceValue(int type) {
    if (type < 0 || type >= PIECE_TYPE_COUNT) return 0;
    return pieceSpec(type)->value;
}

void initEvaluation(void) {
    for (int color = 0; color < 2; color++)
        for (int type = 0; type < PIECE_TYPE_COUNT; type++)
            for (int sq = 0; sq < NUM_SQUARES; sq++)
                PST[color][type][sq] = (int16_t)positionalScore(type, color, sq);
}

int evaluateWhite(const Board *board) {
    int score = 0;

    for (int sq = 0; sq < NUM_SQUARES; sq++) {
        uint8_t code = board->squares[sq];
        if (code == SQUARE_EMPTY) continue;

        int color = pieceCodeColor(code);
        int type = pieceCodeType(code);
        /* Kings cancel in normal play. Skipping their material value keeps
         * kingless Horde/Dunsany positions from looking 20,000 cp down. */
        int value = (type == PIECE_KING ? 0 : pieceValue(type)) + PST[color][type][sq];
        score += color == WHITE ? value : -value;
    }

    return score;
}
