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
    if (type >= 0 && type < PIECE_TYPE_COUNT && pieceSpec(type)->present)
        return (char)tolower((unsigned char)pieceSpec(type)->letter);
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
    char lower = (char)tolower((unsigned char)letter);
    for (int type = 0; type < PIECE_TYPE_COUNT; type++) {
        if (pieceSpec(type)->present
            && (char)tolower((unsigned char)pieceSpec(type)->letter) == lower)
            return type;
    }
    switch (lower) {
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

    if (move->flags & MOVE_LAUNCH) {
        char target[8];
        squareToName(move->to, target, sizeof(target));
        snprintf(out, outSize, "@%s", target);
        return;
    }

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

    int used = 0;
    used += snprintf(out + used, outSize - used, "%s", from);
    for (int i = 0; i < move->pathLen && used < (int)outSize; i++) {
        char step[8];
        squareToName(move->path[i], step, sizeof(step));
        used += snprintf(out + used, outSize - used, "%s", step);
    }
    if (used < (int)outSize) {
        if (move->promotion != PIECE_NONE)
            used += snprintf(out + used, outSize - used, "%s%c", to,
                             promotionLetter(move->promotion));
        else
            used += snprintf(out + used, outSize - used, "%s", to);
    }

    if (VARIANT.rules.duck) {
        if (move->duckTo != SQUARE_EMPTY) {
            char duck[8];
            squareToName(move->duckTo, duck, sizeof(duck));
            snprintf(out + used, outSize - used, ":%s", duck);
        } else {
            snprintf(out + used, outSize - used, ":-");
        }
    } else if (move->gateType != PIECE_NONE) {
        snprintf(out + used, outSize - used, "=%c",
                 (char)tolower((unsigned char)pieceSpec(move->gateType)->letter));
    }
}

/* Long algebraic with optional chain, gate, duck and launch suffixes. */
bool parseUciMove(const Board *board, const char *text, Move *out) {
    if (!text || !out) return false;

    char normalized[64];
    size_t n = 0;
    for (const char *p = text; *p && n + 1 < sizeof(normalized); p++) {
        if (isspace((unsigned char)*p)) continue;
        normalized[n++] = (char)tolower((unsigned char)*p);
    }
    normalized[n] = '\0';

    /* Missile launch: @<square>. */
    if (normalized[0] == '@') {
        int consumed = 0;
        int to = nameToSquareN(normalized + 1, &consumed);
        if (to == SQ_NONE || normalized[1 + consumed] != '\0') return false;
        Board copy = *board;
        Move legal[MAX_MOVES];
        int count = generateLegalMoves(&copy, legal, MAX_MOVES);
        for (int i = 0; i < count; i++) {
            if ((legal[i].flags & MOVE_LAUNCH) && legal[i].to == to) {
                *out = legal[i];
                return true;
            }
        }
        return false;
    }

    /* Drop: <piece-letter>@<square>. */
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

    /* Split the optional duck and gate suffixes. */
    char duckText[8] = "";
    char gateChar = 0;
    char *colon = strchr(normalized, ':');
    if (colon) { *colon = '\0'; snprintf(duckText, sizeof(duckText), "%s", colon + 1); }
    char *equals = strchr(normalized, '=');
    if (equals) { *equals = '\0'; gateChar = equals[1]; }

    int fromLen = 0;
    int from = nameToSquareN(normalized, &fromLen);
    if (from == SQ_NONE) return false;

    int squares[12];
    int squareCount = 0;
    int offset = fromLen;
    while (normalized[offset] != '\0' && squareCount < 12) {
        int consumed = 0;
        int sq = nameToSquareN(normalized + offset, &consumed);
        if (sq == SQ_NONE) break;
        squares[squareCount++] = sq;
        offset += consumed;
    }
    if (squareCount == 0) return false;

    char promoChar = 0;
    if (normalized[offset] != '\0') {
        promoChar = normalized[offset];
        offset++;
    }
    if (normalized[offset] != '\0') return false;

    int to = squares[squareCount - 1];

    Board copy = *board;
    Move legal[MAX_MOVES];
    int count = generateLegalMoves(&copy, legal, MAX_MOVES);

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
        if (legal[i].pathLen != squareCount - 1) continue;
        bool pathOk = true;
        for (int j = 0; j < legal[i].pathLen; j++)
            if (legal[i].path[j] != squares[j]) pathOk = false;
        if (!pathOk) continue;

        if (promoChar != 0) {
            if (legal[i].promotion == PIECE_NONE) continue;
            if (promotionLetter(legal[i].promotion) == promoChar) {
                *out = legal[i];
                return true;
            }
            continue;
        }
        if (legal[i].promotion != PIECE_NONE && legal[i].promotion != PIECE_QUEEN)
            continue;
        if (legal[i].promotion == PIECE_QUEEN && queenFallback < 0)
            queenFallback = i;
        if (legal[i].promotion != PIECE_NONE) continue;

        if (duckText[0]) {
            int duckConsumed = 0;
            int duckSq = strcmp(duckText, "-") == 0 ? SQUARE_EMPTY
                : nameToSquareN(duckText, &duckConsumed);
            if (duckSq == SQ_NONE) continue;
            if (legal[i].duckTo != duckSq) continue;
        }
        if (gateChar) {
            if (legal[i].gateType == PIECE_NONE) continue;
            if ((char)tolower((unsigned char)pieceSpec(legal[i].gateType)->letter)
                != gateChar) continue;
        }
        *out = legal[i];
        return true;
    }

    if (queenFallback >= 0) {
        *out = legal[queenFallback];
        return true;
    }
    return false;
}
