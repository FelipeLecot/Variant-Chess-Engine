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
        case PIECE_CANNON:     return 'c';
        case PIECE_ELEPHANT:   return 'e';
        case PIECE_CHANCELLOR: return 'l';
        case PIECE_ARCHBISHOP: return 'a';
        case PIECE_AMAZON:     return 'z';
        case PIECE_LEOPARD:    return 's';
        case PIECE_UNICORN:    return 'u';
        case PIECE_HAWK:       return 'v';
        case PIECE_FORTRESS:   return 'y';
        case PIECE_SPIDER:     return 't';
        default:               return '?';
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
        case 'l': return PIECE_CHANCELLOR;
        case 'a': return PIECE_ARCHBISHOP;
        case 'z': return PIECE_AMAZON;
        case 's': return PIECE_LEOPARD;
        case 'u': return PIECE_UNICORN;
        case 'v': return PIECE_HAWK;
        case 'y': return PIECE_FORTRESS;
        case 't': return PIECE_SPIDER;
        default:  return -1;
    }
}

void moveToUci(const Move *move, char *out, size_t outSize) {
    if (outSize == 0) return;

    char to[8];
    squareToName(move->to, to, sizeof(to));

    if (move->flags & MOVE_DROP) {
        char letter = pieceSpec(move->piece)->letter;
        snprintf(out, outSize, "%c@%s", (char)tolower((unsigned char)letter), to);
        return;
    }

    char from[8];
    squareToName(move->from, from, sizeof(from));

    if (VARIANT.rules.startMode == START_CHESS960 && (move->flags & MOVE_CASTLE)
        && move->castleRookFrom != SQUARE_EMPTY) {
        char rook[8];
        squareToName(move->castleRookFrom, rook, sizeof(rook));
        snprintf(out, outSize, "%s%s", from, rook);
        return;
    }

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

    /* Drop / reserve entry: <piece-letter>@<square>, for example f@e1. */
    if (normalized[0] && normalized[1] == '@') {
        int dropType = -1;
        for (int type = 0; type < PIECE_TYPE_COUNT; type++) {
            if (pieceSpec(type)->present
                && (char)tolower((unsigned char)pieceSpec(type)->letter) == normalized[0]) {
                dropType = type;
                break;
            }
        }
        if (dropType < 0) return false;

        int consumed = 0;
        int to = nameToSquareN(normalized + 2, &consumed);
        if (to == SQ_NONE || normalized[2 + consumed] != '\0') return false;

        Board copy = *board;
        Move legal[MAX_MOVES];
        int count = generateLegalMoves(&copy, legal, MAX_MOVES);
        for (int i = 0; i < count; i++) {
            if ((legal[i].flags & MOVE_DROP) && legal[i].piece == dropType
                && legal[i].to == to) {
                *out = legal[i];
                return true;
            }
        }
        return false;
    }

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

    /* Chess960 UCI uses king-takes-rook notation for castling; prefer it when
     * the destination is the castling rook. Also prefer the castling move when
     * a king destination such as c1 could be either a normal step or a castle. */
    if (VARIANT.rules.startMode == START_CHESS960) {
        for (int i = 0; i < count; i++) {
            if (!(legal[i].flags & MOVE_CASTLE) || legal[i].from != from) continue;
            if (legal[i].to == to || legal[i].castleRookFrom == to) {
                *out = legal[i];
                return true;
            }
        }
    }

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
