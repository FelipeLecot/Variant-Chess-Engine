#ifndef MOVEGEN_H
#define MOVEGEN_H

#include <stdbool.h>

#include "typedefs.h"

/* Pseudo-legal generation: every move that follows the piece-movement rules,
 * including moves that leave the mover's own king in check. */
int generatePseudoMoves(const Board *board, Move *moves, int max, bool capturesOnly);

/* Pseudo-legal generation plus the self-check filter. */
int generateLegalMoves(Board *board, Move *moves, int max);

/* Captures, en passant, and promotion pushes. Used by quiescence. */
int generateCaptureMoves(Board *board, Move *moves, int max);

bool moveIsLegal(const Board *board, const Move *move);

/* GAME_ON when play continues, otherwise the terminal result. */
int gameResult(const Board *board);

/* Variant-aware terminal check. `legalMoveCount` is the number of legal moves
 * in the position; callers already generate it. */
int gameStatus(const Board *board, int legalMoveCount);

/* True when `color`'s king is missing from the board (defensive check). */
bool kingPresent(const Board *board, int color);

#endif
