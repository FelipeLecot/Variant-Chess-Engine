#ifndef PERFT_H
#define PERFT_H

#include <stdint.h>

#include "typedefs.h"

/* Counts leaf nodes at the given depth. Used by tests and `bench`. */
uint64_t perft(Board *board, int depth);

/* Prints the per-root-move split, the standard way to debug a perft mismatch. */
void perftDivide(Board *board, int depth);

#endif
