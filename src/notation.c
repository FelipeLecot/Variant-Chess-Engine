#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "board.h"
#include "geometry.h"
#include "movegen.h"
#include "notation.h"
#include "variant.h"

void squareToName(int sq, char *out, size_t outSize) {
    if (outSize == 0) return;
    if (sq < 0 || sq >= NUM_SQUARES) {
        snprintf(out, outSize, "??");
        return;
    }
    snprintf(out, outSize, "%c%d", 'a' + squareFile(sq), squareRank(sq) + 1);
}

int nameToSquareN(const char *text, int *consumed) {
    if (!text) return SQ_NONE;

    int file;
    if (text[0] >= 'a' && text[0] <= 'z') file = text[0] - 'a';
    else if (text[0] >= 'A' && text[0] <= 'Z') file = text[0] - 'A';
    else return SQ_NONE;

    if (file >= BOARD_FILES) return SQ_NONE;
    if (!isdigit((unsigned char)text[1])) return SQ_NONE;

    int i = 1;
    int rank = 0;
    while (isdigit((unsigned char)text[i])) {
        rank = rank * 10 + (text[i] - '0');
        i++;
    }
    rank -= 1;
    if (rank < 0 || rank >= BOARD_RANKS) return SQ_NONE;

    if (consumed) *consumed = i;
    return fileRankSquare(file, rank);
}

int nameToSquare(const char *text) {
    int consumed = 0;
    int sq = nameToSquareN(text, &consumed);
    if (sq == SQ_NONE) return SQ_NONE;
    return text[consumed] == '\0' ? sq : SQ_NONE;
}

char promotionLetter(int type) {
    switch (type) {
        case PIECE_QUEEN:    return 'q';
        case PIECE_ROOK:     return 'r';
        case PIECE_BISHOP:   return 'b';
        case PIECE_KNIGHT:   return 'n';
        case PIECE_CANNON:   return 'c';
        case PIECE_ELEPHANT: return 'e';
        default:             return '?';
    }
}

int promotionTypeFromLetter(char letter) {
    switch (tolower((unsigned char)letter)) {
        case 'q': return PIECE_QUEEN;
        case 'r': return PIECE_ROOK;
        case 'b': return PIECE_BISHOP;
        case 'n': return PIECE_KNIGHT;
        case 'c': return PIECE_CANNON;
        case 'e': return PIECE_ELEPHANT;
        default:  return -1;
    }
}

void moveToUci(const Move *move, char *out, size_t outSize) {
    if (outSize == 0) return;

    char from[8], to[8];
    squareToName(move->from, from, sizeof(from));
    squareToName(move->to, to, sizeof(to));

    if (move->promotion != PIECE_NONE) {
        snprintf(out, outSize, "%s%s%c", from, to,
                 promotionLetter(move->promotion));
    } else {
        snprintf(out, outSize, "%s%s", from, to);
    }
}

/* Match a generated legal move against the requested text. The engine never
 * trusts a hand-built Move from a protocol string; it re-validates by finding
 * the move in the legal list. */
bool parseUciMove(const Board *board, const char *text, Move *out) {
    if (!text || !out) return false;

    char normalized[32];
    size_t n = 0;
    for (const char *p = text; *p && n + 1 < sizeof(normalized); p++) {
        if (isspace((unsigned char)*p)) continue;
        normalized[n++] = (char)tolower((unsigned char)*p);
    }
    normalized[n] = '\0';

    int fromLen = 0, toLen = 0;
    int from = nameToSquareN(normalized, &fromLen);
    if (from == SQ_NONE) return false;
    int to = nameToSquareN(normalized + fromLen, &toLen);
    if (to == SQ_NONE) return false;

    char promoChar = 0;
    int used = fromLen + toLen;
    if (normalized[used] != '\0') {
        promoChar = normalized[used];
        used++;
    }
    if (normalized[used] != '\0') return false;

    Board copy = *board;
    Move legal[MAX_MOVES];
    int count = generateLegalMoves(&copy, legal, MAX_MOVES);

    int queenFallback = -1;
    for (int i = 0; i < count; i++) {
        if (legal[i].from != from || legal[i].to != to) continue;

        if (promoChar != 0) {
            if (legal[i].promotion == PIECE_NONE) continue;
            if (promotionLetter(legal[i].promotion) == promoChar) {
                *out = legal[i];
                return true;
            }
        } else {
            if (legal[i].promotion == PIECE_NONE) {
                *out = legal[i];
                return true;
            }
            if (legal[i].promotion == PIECE_QUEEN && queenFallback < 0)
                queenFallback = i;
        }
    }

    if (queenFallback >= 0) {
        *out = legal[queenFallback];
        return true;
    }
    return false;
}
