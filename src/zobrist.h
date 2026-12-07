#ifndef ZOBRIST_H
#define ZOBRIST_H

#include <stdint.h>

#include "typedefs.h"

/*
 * Zobrist keys are generated from a fixed-seed xorshift PRNG, so a given
 * variant always produces the same keys across runs. That is deliberate:
 * reproducible hashes make perft/TT debugging and regression tests stable.
 * Unpredictability is not a requirement for Zobrist hashing.
 */

void initZobrist(void);

uint64_t zobPieceKey(int color, int type, int sq);
uint64_t zobSideKey(void);
uint64_t zobCastlingKey(int mask);
uint64_t zobEpKey(int sq);

/* Auxiliary state that is not encoded by the piece placement: three-check
 * counters, reserves and hands, gates, absorbed capabilities, Chess960
 * castling origins. Only the fields that the variant's rules read are hashed,
 * so the key is cheap for plain variants. makeMove() calls it twice. */
uint64_t zobStateKey(const Board *board);

#endif
