#ifndef NOTATION_H
#define NOTATION_H

#include <stdbool.h>
#include <stddef.h>

#include "typedefs.h"

void squareToName(int sq, char *out, size_t outSize);
int nameToSquare(const char *text);
int nameToSquareN(const char *text, int *consumed);

void moveToUci(const Move *move, char *out, size_t outSize);
bool parseUciMove(const Board *board, const char *text, Move *out);

char promotionLetter(int type);
int promotionTypeFromLetter(char letter);

#endif
