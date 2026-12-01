#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "fen.h"
#include "geometry.h"
#include "variant.h"

static int pieceTypeFromLetter(char letter) {
    char upper = (char)toupper((unsigned char)letter);
    for (int type = 0; type < PIECE_TYPE_COUNT; type++) {
        const PieceSpec *spec = pieceSpec(type);
        if (spec->present && spec->letter == upper) return type;
    }
    return -1;
}

static int parseSquareName(const char *text, int *consumed) {
    if (!text || text[0] < 'a' || text[0] > 'z') return SQ_NONE;

    int file = text[0] - 'a';
    if (file >= BOARD_FILES) return SQ_NONE;

    char *end = NULL;
    long rank = strtol(text + 1, &end, 10);
    if (end == text + 1) return SQ_NONE;

    int rankIndex = (int)rank - 1;
    if (rankIndex < 0 || rankIndex >= BOARD_RANKS) return SQ_NONE;

    if (consumed) *consumed = (int)(end - text);
    return fileRankSquare(file, rankIndex);
}

static bool parsePlacement(Board *board, const char *placement,
                           char *error, size_t errorSize) {
    int rank = BOARD_RANKS - 1;
    int file = 0;

    for (const char *p = placement; *p; p++) {
        if (*p == '/') {
            if (file != BOARD_FILES) {
                snprintf(error, errorSize,
                         "rank %d has %d files, expected %d", rank + 1, file, BOARD_FILES);
                return false;
            }
            rank--;
            file = 0;
            if (rank < 0 && p[1] != '\0') {
                snprintf(error, errorSize, "too many ranks");
                return false;
            }
            continue;
        }

        if (isdigit((unsigned char)*p)) {
            int empties = 0;
            while (isdigit((unsigned char)*p)) {
                empties = empties * 10 + (*p - '0');
                p++;
            }
            p--;
            file += empties;
            if (file > BOARD_FILES) {
                snprintf(error, errorSize, "rank %d overflows", rank + 1);
                return false;
            }
            continue;
        }

        int type = pieceTypeFromLetter(*p);
        if (type < 0) {
            snprintf(error, errorSize, "unknown piece '%c'", *p);
            return false;
        }
        if (file >= BOARD_FILES || rank < 0) {
            snprintf(error, errorSize, "too many squares on rank %d", rank + 1);
            return false;
        }

        int color = isupper((unsigned char)*p) ? WHITE : BLACK;
        int sq = fileRankSquare(file, rank);
        board->squares[sq] = (uint8_t)pieceCode(color, type);
        file++;
    }

    if (file != BOARD_FILES || rank != 0) {
        snprintf(error, errorSize, "placement ends on rank %d with %d files",
                 rank + 1, file);
        return false;
    }
    return true;
}

static bool parseCastling(Board *board, const char *text) {
    board->castling = 0;
    if (strcmp(text, "-") == 0) return true;

    for (const char *p = text; *p; p++) {
        switch (*p) {
            case 'K': board->castling |= CASTLE_WK; break;
            case 'Q': board->castling |= CASTLE_WQ; break;
            case 'k': board->castling |= CASTLE_BK; break;
            case 'q': board->castling |= CASTLE_BQ; break;
            default: return false;
        }
    }
    return true;
}

bool parseFen(Board *board, const char *fen, char *error, size_t errorSize) {
    char buffer[FEN_MAX];
    char localError[128];

    if (!error) { error = localError; errorSize = sizeof(localError); }
    if (errorSize) error[0] = '\0';

    if (!fen) {
        snprintf(error, errorSize, "empty FEN");
        return false;
    }
    if (strlen(fen) >= sizeof(buffer)) {
        snprintf(error, errorSize, "FEN too long");
        return false;
    }
    strcpy(buffer, fen);

    char *fields[6] = {0};
    int fieldCount = 0;
    char *save = NULL;
    for (char *token = strtok_r(buffer, " ", &save);
         token && fieldCount < 6;
         token = strtok_r(NULL, " ", &save)) {
        fields[fieldCount++] = token;
    }

    if (fieldCount < 1) {
        snprintf(error, errorSize, "missing placement");
        return false;
    }

    boardClear(board);
    if (!parsePlacement(board, fields[0], error, errorSize)) return false;

    /* Castling and en passant in a stored position are only meaningful when the
     * corresponding piece is actually there. FEN is allowed to be redundant, so
     * we accept the field as written and let move generation verify it. */
    board->turn = WHITE;
    if (fieldCount >= 2) {
        if (strcmp(fields[1], "w") == 0) board->turn = WHITE;
        else if (strcmp(fields[1], "b") == 0) board->turn = BLACK;
        else {
            snprintf(error, errorSize, "bad side to move '%s'", fields[1]);
            return false;
        }
    }

    board->castling = 0;
    if (fieldCount >= 3 && !parseCastling(board, fields[2])) {
        snprintf(error, errorSize, "bad castling field '%s'", fields[2]);
        return false;
    }

    board->epSquare = SQ_NONE;
    if (fieldCount >= 4 && strcmp(fields[3], "-") != 0) {
        int consumed = 0;
        int sq = parseSquareName(fields[3], &consumed);
        if (sq == SQ_NONE || fields[3][consumed] != '\0') {
            snprintf(error, errorSize, "bad en-passant square '%s'", fields[3]);
            return false;
        }
        board->epSquare = (int8_t)sq;
    }

    board->halfmoves = 0;
    if (fieldCount >= 5) {
        long value = strtol(fields[4], NULL, 10);
        if (value < 0) value = 0;
        if (value > 65535) value = 65535;
        board->halfmoves = (uint16_t)value;
    }

    board->fullmoves = 1;
    if (fieldCount >= 6) {
        long value = strtol(fields[5], NULL, 10);
        if (value < 1) value = 1;
        if (value > 65535) value = 65535;
        board->fullmoves = (uint16_t)value;
    }

    if (!VARIANT.castling.enabled) board->castling = 0;

    boardRecompute(board);
    return true;
}

void boardToFen(const Board *board, char *out, size_t outSize) {
    size_t used = 0;
    if (outSize == 0) return;

    for (int rank = BOARD_RANKS - 1; rank >= 0; rank--) {
        int empty = 0;
        for (int file = 0; file < BOARD_FILES; file++) {
            int sq = fileRankSquare(file, rank);
            int code = board->squares[sq];
            if (code == SQUARE_EMPTY) {
                empty++;
                continue;
            }
            if (empty) {
                used += (size_t)snprintf(out + used, outSize - used, "%d", empty);
                empty = 0;
            }
            char letter = pieceSpec(pieceCodeType(code))->letter;
            if (pieceCodeColor(code) == BLACK) letter = (char)tolower((unsigned char)letter);
            used += (size_t)snprintf(out + used, outSize - used, "%c", letter);
            if (used >= outSize) return;
        }
        if (empty)
            used += (size_t)snprintf(out + used, outSize - used, "%d", empty);
        if (rank > 0)
            used += (size_t)snprintf(out + used, outSize - used, "/");
        if (used >= outSize) return;
    }

    used += (size_t)snprintf(out + used, outSize - used, " %c ",
                             board->turn == WHITE ? 'w' : 'b');

    if (board->castling == 0) {
        used += (size_t)snprintf(out + used, outSize - used, "-");
    } else {
        if (board->castling & CASTLE_WK) used += (size_t)snprintf(out + used, outSize - used, "K");
        if (board->castling & CASTLE_WQ) used += (size_t)snprintf(out + used, outSize - used, "Q");
        if (board->castling & CASTLE_BK) used += (size_t)snprintf(out + used, outSize - used, "k");
        if (board->castling & CASTLE_BQ) used += (size_t)snprintf(out + used, outSize - used, "q");
    }

    used += (size_t)snprintf(out + used, outSize - used, " ");
    if (board->epSquare == SQ_NONE) {
        used += (size_t)snprintf(out + used, outSize - used, "-");
    } else {
        used += (size_t)snprintf(out + used, outSize - used, "%c%d",
                                 'a' + squareFile(board->epSquare),
                                 squareRank(board->epSquare) + 1);
    }

    snprintf(out + used, outSize - used, " %u %u",
             board->halfmoves, board->fullmoves);
}

Board boardFromFen(const char *fen) {
    Board board;
    char error[128];
    if (!parseFen(&board, fen, error, sizeof(error))) {
        fprintf(stderr, "FEN error: %s (%s)\n", error, fen ? fen : "(null)");
        boardClear(&board);
    }
    return board;
}

Board boardStart(void) {
    return boardFromFen(VARIANT.startFen);
}
