#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>
#include <stdint.h>

#include "typedefs.h"

void boardClear(Board *board);

/* Rebuild every derived field (bitboards, occupancy, king squares, hash) from
 * the mailbox. Used by the FEN parser and by any bulk mutation path. */
void boardRecompute(Board *board);

uint64_t boardComputeHash(const Board *board);

int boardPieceAt(const Board *board, int sq);
int boardPieceColor(const Board *board, int sq);
int boardPieceType(const Board *board, int sq);

void boardPutPiece(Board *board, int sq, int color, int type);
void boardRemovePiece(Board *board, int sq);

/* Builds the reverse attack tables. Call after initGeometry(). */
void initAttackTables(void);

/* Attacks of one piece of `type` and `color` on `sq` (all PieceSpec
 * components; pawns give their capture squares). */
Bitboard pieceAttacks(int type, int color, int sq, Bitboard occupancy);

/* Attack mask of one side: every square that side could move to or capture. */
Bitboard attacksBy(const Board *board, int color);
bool isSquareAttacked(const Board *board, int sq, int color);
bool inCheck(const Board *board, int color);

/* Apply a pseudo-legal move. Legality must already have been checked; this
 * function does not test for self-check. */
void makeMove(Board *board, const Move *move);

int boardCountPieces(const Board *board, int color, int type);

void printBoard(const Board *board);

#endif
