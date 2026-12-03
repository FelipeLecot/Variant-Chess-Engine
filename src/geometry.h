#ifndef GEOMETRY_H
#define GEOMETRY_H

#include <stdbool.h>
#include <stdint.h>

#include "typedefs.h"
#include "variant.h"

/*
 * Geometry is generated once at startup, never hand-written.
 *
 * This is the generalization of the hex engine's per-ray tables. A ray is just
 * an ordered list of cells; the builder walks a direction delta from every
 * cell until it leaves the board. Nothing downstream knows whether the board is
 * 6x6, 10x10, 91-cell hex, or something else.
 *
 * The only rectangular-specific code is stepSquare(). A future non-rectangular
 * variant supplies its own stepping function and the rest of this module keeps
 * working unchanged.
 */

typedef struct {
    int16_t squares[MAX_RAY_LEN];
    uint8_t len;
} Ray;

void initGeometry(void);
void freeGeometry(void);

int squareFile(int sq);
int squareRank(int sq);
int fileRankSquare(int file, int rank);
int stepSquare(int sq, int fileDelta, int rankDelta);
int stepDirection(int sq, int direction);

/* Ray accessors. `dir` is group-local, 0..rayGroupDirCount(group)-1. */
const Ray *rayAt(int rayGroup, int sq, int dir);
int rayGroupDirCount(int rayGroup);
int rayGroupCount(void);

Bitboard leaperAttacks(int leapGroup, int sq);
Bitboard rayAttacks(int rayGroup, int sq, int dir, Bitboard occupancy);
Bitboard riderAttacks(int rayGroup, int sq, uint16_t mask, Bitboard occupancy);
/* Ray attacks truncated after `maxRange` squares. maxRange 0 = unlimited. */
Bitboard riderAttacksRange(int rayGroup, int sq, uint16_t mask, Bitboard occupancy,
                           int maxRange);

/* Cannon: quiet rook-like moves plus the first occupied square after exactly
 * one screen, in every direction selected by mask. */
Bitboard cannonAttacks(int rayGroup, int sq, uint16_t mask, Bitboard occupancy);

/* Grasshopper: jump over exactly one piece and land on the next square. */
Bitboard grasshopperAttacks(int rayGroup, int sq, uint16_t mask, Bitboard occupancy);

/* Nightrider: repeat one leaper delta until the edge or a blocker. */
Bitboard nightriderAttacks(int leapGroup, int sq, Bitboard occupancy);

#endif
