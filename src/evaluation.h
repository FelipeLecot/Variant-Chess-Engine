#ifndef EVALUATION_H
#define EVALUATION_H

#include "typedefs.h"

void initEvaluation(void);

/* White-positive centipawn score. */
int evaluateWhite(const Board *board);

/* Side-to-move relative score, the convention negamax and UCI use. */
static inline int evaluateSideToMove(const Board *board) {
    int score = evaluateWhite(board);
    return board->turn == WHITE ? score : -score;
}

int pieceValue(int type);

/* Replaces the value of one piece type for tuning; 0 restores the PieceSpec
 * value. */
void setPieceValue(int type, int value);

/* The generated piece-square score of `type` for `color` on `sq`. */
int pieceSquareScore(int type, int color, int sq);

/* Expected number of moves of a piece on `sq` when every other square is
 * occupied with probability `density`, half by each side. */
double expectedMobility(int type, int color, int sq, double density);
double meanMobility(int type, int color, double density);

#endif
