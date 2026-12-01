#ifndef FEN_H
#define FEN_H

#include <stdbool.h>
#include <stddef.h>

#include "typedefs.h"

#define FEN_MAX 512

/* Parses a variant FEN. Returns false and fills `error` on malformed input. */
bool parseFen(Board *board, const char *fen, char *error, size_t errorSize);

void boardToFen(const Board *board, char *out, size_t outSize);

Board boardFromFen(const char *fen);
Board boardStart(void);

#endif
