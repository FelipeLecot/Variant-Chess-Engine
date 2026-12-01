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

#endif
