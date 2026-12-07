#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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

static void resetCastlingHomes(Board *board) {
    for (int color = 0; color < 2; color++) {
        for (int king = 0; king < MAX_KINGS; king++) {
            board->castlingKingHome[color][king] = board->kingSquare[color][king];
            board->castlingRookHome[color][king][0] = SQ_NONE;
            board->castlingRookHome[color][king][1] = SQ_NONE;
        }
    }
}

static void initCastlingHomes(Board *board) {
    for (int color = 0; color < 2; color++) {
        for (int king = 0; king < MAX_KINGS; king++) {
            board->castlingKingHome[color][king] = VARIANT.castling.enabled
                ? VARIANT.castling.kingHome[color][king] : SQ_NONE;
            for (int side = 0; side < 2; side++) {
                board->castlingRookHome[color][king][side] = VARIANT.castling.enabled
                    ? VARIANT.castling.rookHome[color][king][side] : SQ_NONE;
            }
        }
    }
}

/* Infer the outermost rooks on each side of every king. Used by Chess960 FENs
 * that use KQkq rather than Shredder file letters. */
static void inferCastlingHomes(Board *board) {
    resetCastlingHomes(board);
    for (int color = 0; color < 2; color++) {
        for (int kingSlot = 0; kingSlot < MAX_KINGS; kingSlot++) {
            int king = board->kingSquare[color][kingSlot];
            if (king == SQ_NONE) continue;
            int rank = squareRank(king);
            int kingFile = squareFile(king);
            for (int file = kingFile + 1; file < BOARD_FILES; file++) {
                int sq = fileRankSquare(file, rank);
                if (board->squares[sq] != SQUARE_EMPTY
                    && pieceCodeType(board->squares[sq]) == PIECE_ROOK
                    && pieceCodeColor(board->squares[sq]) == color) {
                    board->castlingRookHome[color][kingSlot][0] = (int16_t)sq;
                }
            }
            for (int file = kingFile - 1; file >= 0; file--) {
                int sq = fileRankSquare(file, rank);
                if (board->squares[sq] != SQUARE_EMPTY
                    && pieceCodeType(board->squares[sq]) == PIECE_ROOK
                    && pieceCodeColor(board->squares[sq]) == color) {
                    board->castlingRookHome[color][kingSlot][1] = (int16_t)sq;
                }
            }
        }
    }
}

/* Shredder-FEN castling letters name the rook file. Find the nearest king on
 * that rank so a board with two armies can still parse its rights. */
static int kingForRookFile(const Board *board, int color, int file) {
    int best = -1;
    int bestScore = BOARD_FILES * 4;
    int half = file < BOARD_FILES / 2 ? 0 : 1;
    for (int king = 0; king < MAX_KINGS; king++) {
        int sq = board->kingSquare[color][king];
        if (sq == SQ_NONE) continue;
        int kingFile = squareFile(sq);
        int kingHalf = kingFile < BOARD_FILES / 2 ? 0 : 1;
        /* Prefer the nearest king, then the king on the same half of the
         * board. That keeps i1 with the m1 army in Double Chess. */
        int score = abs(kingFile - file) * 2 + (kingHalf == half ? 0 : 1);
        if (score < bestScore) {
            bestScore = score;
            best = king;
        }
    }
    return best;
}

static bool parseCastling(Board *board, const char *text) {
    board->castling = 0;
    if (strcmp(text, "-") == 0) return true;

    if (VARIANT.rules.startMode == START_CHESS960) {
        inferCastlingHomes(board);
    } else {
        initCastlingHomes(board);
    }

    for (const char *p = text; *p; p++) {
        switch (*p) {
            case 'K': board->castling |= CASTLE_WK; break;
            case 'Q': board->castling |= CASTLE_WQ; break;
            case 'k': board->castling |= CASTLE_BK; break;
            case 'q': board->castling |= CASTLE_BQ; break;
            default:
                if ((*p >= 'A' && *p <= 'P') || (*p >= 'a' && *p <= 'p')) {
                    int color = (*p >= 'A' && *p <= 'Z') ? WHITE : BLACK;
                    int file = tolower((unsigned char)*p) - 'a';
                    if (file >= BOARD_FILES) return false;
                    int king = kingForRookFile(board, color, file);
                    if (king < 0) return false;
                    int kingSq = board->kingSquare[color][king];
                    int rank = squareRank(kingSq);
                    int rook = fileRankSquare(file, rank);
                    int side = file > squareFile(kingSq) ? 0 : 1;
                    board->castlingRookHome[color][king][side] = (int16_t)rook;
                    board->castling |= VARIANT.castling.rightBit[color][king][side];
                } else {
                    return false;
                }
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

    char *fields[8] = {0};
    int fieldCount = 0;
    char *save = NULL;
    for (char *token = strtok_r(buffer, " ", &save);
         token && fieldCount < 8;
         token = strtok_r(NULL, " ", &save)) {
        fields[fieldCount++] = token;
    }

    if (fieldCount < 1) {
        snprintf(error, errorSize, "missing placement");
        return false;
    }

    boardClear(board);
    if (!parsePlacement(board, fields[0], error, errorSize)) return false;
    /* Fill the derived bitboards and king squares before castling inference. */
    boardRecompute(board);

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
    board->epTargets = bbEmptyValue();
    if (fieldCount >= 4 && strcmp(fields[3], "-") != 0) {
        int consumed = 0;
        int sq = parseSquareName(fields[3], &consumed);
        if (sq == SQ_NONE || fields[3][consumed] != '\0') {
            snprintf(error, errorSize, "bad en-passant square '%s'", fields[3]);
            return false;
        }
        board->epSquare = (int16_t)sq;
        bbSetBit(&board->epTargets, sq);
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

    /* Optional variant-state extension: ;fh=1111;lm=0,0;checks=00 */
    board->checkCount[WHITE] = 0;
    board->checkCount[BLACK] = 0;
    if (VARIANT.rules.falconHunter) {
        for (int color = 0; color < 2; color++)
            for (int f = 0; f < 2; f++) board->fairyInHand[color][f] = 1;
        board->lostMajors[WHITE] = 0;
        board->lostMajors[BLACK] = 0;
    }
    for (int i = 6; i < fieldCount; i++) {
        char *part = fields[i];
        while (part && *part) {
            char *next = strchr(part, ';');
            if (next) *next++ = '\0';
            if (strncmp(part, "fh=", 3) == 0 && strlen(part) >= 7) {
                board->fairyInHand[WHITE][0] = part[3] == '1';
                board->fairyInHand[WHITE][1] = part[4] == '1';
                board->fairyInHand[BLACK][0] = part[5] == '1';
                board->fairyInHand[BLACK][1] = part[6] == '1';
            } else if (strncmp(part, "lm=", 3) == 0) {
                int w = 0, b = 0;
                if (sscanf(part + 3, "%d,%d", &w, &b) == 2) {
                    board->lostMajors[WHITE] = (uint8_t)w;
                    board->lostMajors[BLACK] = (uint8_t)b;
                }
            } else if (strncmp(part, "checks=", 7) == 0 && strlen(part) >= 9) {
                board->checkCount[WHITE] = (uint8_t)(part[7] - '0');
                board->checkCount[BLACK] = (uint8_t)(part[8] - '0');
            } else if (strncmp(part, "m=", 2) == 0) {
                char *item = part + 2;
                int index = 0;
                while (*item && index < 4) {
                    char *comma = strchr(item, ',');
                    if (comma) *comma = '\0';
                    if (strcmp(item, "-") != 0 && strlen(item) >= 2) {
                        int type = -1;
                        char letter = (char)toupper((unsigned char)item[0]);
                        for (int t = 0; t < PIECE_TYPE_COUNT; t++) {
                            if (pieceSpec(t)->present && pieceSpec(t)->letter == letter) {
                                type = t;
                                break;
                            }
                        }
                        int file = item[1] == '-' ? SQ_NONE : (unsigned char)item[1] - 'a';
                        if (type >= 0 && (file == SQ_NONE || (file >= 0 && file < BOARD_FILES))) {
                            int color = index / 2;
                            int slot = index % 2;
                            board->musketeerType[color][slot] = (uint8_t)type;
                            board->musketeerGate[color][slot] = (int8_t)file;
                        }
                    }
                    index++;
                    if (!comma) break;
                    item = comma + 1;
                }
            } else if (strncmp(part, "duck=", 5) == 0) {
                if (strcmp(part + 5, "-") == 0) {
                    board->duckSquare = SQ_NONE;
                } else {
                    int consumed = 0;
                    int sq = parseSquareName(part + 5, &consumed);
                    if (sq != SQ_NONE && part[5 + consumed] == '\0')
                        board->duckSquare = (int8_t)sq;
                }
            } else if (strncmp(part, "h=", 2) == 0) {
                char *group = part + 2;
                for (int color = 0; color < 2; color++) {
                    char *comma = strchr(group, ',');
                    if (comma) *comma = '\0';
                    for (const char *c = group; *c; c++) {
                        int type = pieceTypeFromLetter(*c);
                        if (type >= 0 && board->hand[color][type] < 255)
                            board->hand[color][type]++;
                    }
                    if (!comma) break;
                    group = comma + 1;
                }
            } else if (strncmp(part, "s=", 2) == 0) {
                if (strlen(part) >= 6) {
                    board->seirawanInHand[WHITE][0] = part[2] == '1';
                    board->seirawanInHand[WHITE][1] = part[3] == '1';
                    board->seirawanInHand[BLACK][0] = part[5] == '1';
                    board->seirawanInHand[BLACK][1] = part[6] == '1';
                }
            } else if (strncmp(part, "g=", 2) == 0) {
                unsigned wm = 0, bm = 0;
                if (sscanf(part + 2, "%x,%x", &wm, &bm) >= 1) {
                    for (int sq = 0; sq < NUM_SQUARES && sq < 32; sq++) {
                        if (wm & (1u << sq)) bbSetBit(&board->vacated[WHITE], sq);
                        if (bm & (1u << sq)) bbSetBit(&board->vacated[BLACK], sq);
                    }
                }
            } else if (strncmp(part, "a=", 2) == 0) {
                char *item = part + 2;
                while (*item) {
                    char *comma = strchr(item, ',');
                    if (comma) *comma = '\0';
                    char *eq = strchr(item, '=');
                    if (eq) {
                        int consumed = 0;
                        int sq = parseSquareName(item, &consumed);
                        unsigned mask = 0;
                        if (sq != SQ_NONE && sscanf(eq + 1, "%x", &mask) == 1)
                            board->absorbMask[sq] = (uint8_t)mask;
                    }
                    if (!comma) break;
                    item = comma + 1;
                }
            } else if (strncmp(part, "p=", 2) == 0) {
                char *group = part + 2;
                for (int color = 0; color < 2; color++) {
                    char *comma = strchr(group, ',');
                    if (comma) *comma = '\0';
                    for (const char *c = group; *c; c++) {
                        int type = pieceTypeFromLetter(*c);
                        if (type >= 0 && board->capturedPool[color][type] < 255)
                            board->capturedPool[color][type]++;
                    }
                    if (!comma) break;
                    group = comma + 1;
                }
            } else if (strncmp(part, "pr=", 3) == 0) {
                char *item = part + 3;
                while (*item) {
                    char *comma = strchr(item, ',');
                    if (comma) *comma = '\0';
                    int consumed = 0;
                    int sq = parseSquareName(item, &consumed);
                    if (sq != SQ_NONE && item[consumed] == '\0') {
                        int code = board->squares[sq];
                        if (code != SQUARE_EMPTY)
                            bbSetBit(&board->promoted[pieceCodeColor(code)], sq);
                    }
                    if (!comma) break;
                    item = comma + 1;
                }
            } else if (strncmp(part, "ep=", 3) == 0) {
                board->epTargets = bbEmptyValue();
                char *item = part + 3;
                while (*item) {
                    char *comma = strchr(item, ',');
                    if (comma) *comma = '\0';
                    int consumed = 0;
                    int sq = parseSquareName(item, &consumed);
                    if (sq != SQ_NONE && item[consumed] == '\0')
                        bbSetBit(&board->epTargets, sq);
                    if (!comma) break;
                    item = comma + 1;
                }
                if (board->epSquare == SQ_NONE && !bbIsEmpty(board->epTargets))
                    board->epSquare = (int16_t)bbLsb(board->epTargets);
            }
            part = next;
        }
    }

    /* Recover the pawn that just multi-pushed. It sits one push step beyond
     * one of the crossed squares. Standard and Berolina pawns have different
     * geometries, so probe both. */
    board->epVictimSquare = SQ_NONE;
    if (!bbIsEmpty(board->epTargets)) {
        int mover = opponent(board->turn);
        Bitboard targets = board->epTargets;
        while (!bbIsEmpty(targets) && board->epVictimSquare == SQ_NONE) {
            int target = bbLsb(targets);
            bbClearBit(&targets, target);
            for (int p = 0; p < VARIANT.pawns.pushCount[mover]; p++) {
                int victim = stepDirection(target, VARIANT.pawns.pushDir[mover][p]);
                if (victim != SQ_NONE && board->squares[victim] != SQUARE_EMPTY
                    && pieceCodeColor(board->squares[victim]) == mover
                    && pieceCodeType(board->squares[victim]) == PIECE_PAWN) {
                    board->epVictimSquare = (int16_t)victim;
                    break;
                }
            }
            for (int p = 0;
                 p < VARIANT.berolinaPawns.pushCount[mover]
                 && board->epVictimSquare == SQ_NONE;
                 p++) {
                int victim = stepDirection(target,
                                           VARIANT.berolinaPawns.pushDir[mover][p]);
                if (victim != SQ_NONE && board->squares[victim] != SQUARE_EMPTY
                    && pieceCodeColor(board->squares[victim]) == mover
                    && pieceCodeType(board->squares[victim]) == PIECE_BEROLINA) {
                    board->epVictimSquare = (int16_t)victim;
                    break;
                }
            }
        }
    }

    /* Absorption masks are part of the hash, so set them before the hash is
     * computed. */
    if (VARIANT.rules.absorption) {
        for (int sq = 0; sq < NUM_SQUARES; sq++) {
            if (board->squares[sq] == SQUARE_EMPTY) continue;
            int type = pieceCodeType(board->squares[sq]);
            uint8_t mask = type == PIECE_PAWN ? 1
                : type == PIECE_KNIGHT ? 2
                : type == PIECE_BISHOP ? 4
                : type == PIECE_ROOK ? 8
                : type == PIECE_QUEEN ? 12 : 0;
            if (board->absorbMask[sq] == 0) board->absorbMask[sq] = mask;
        }
    }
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

    bool fileCastling = VARIANT.rules.startMode == START_CHESS960
        || VARIANT.castling.kingCount[WHITE] > 1
        || VARIANT.castling.kingCount[BLACK] > 1;
    if (board->castling == 0) {
        used += (size_t)snprintf(out + used, outSize - used, "-");
    } else if (fileCastling) {
        for (int color = 0; color < 2; color++) {
            for (int king = 0; king < MAX_KINGS; king++) {
                for (int side = 0; side < 2; side++) {
                    int bit = VARIANT.castling.rightBit[color][king][side];
                    if (!(board->castling & bit)) continue;
                    int rook = board->castlingRookHome[color][king][side];
                    if (rook == SQ_NONE) continue;
                    char letter = (char)('a' + squareFile(rook));
                    if (color == WHITE) letter = (char)toupper((unsigned char)letter);
                    used += (size_t)snprintf(out + used, outSize - used, "%c", letter);
                }
            }
        }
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

    used += (size_t)snprintf(out + used, outSize - used, " %u %u",
                             board->halfmoves, board->fullmoves);

    if (bbPopcount(board->epTargets) > 1) {
        used += (size_t)snprintf(out + used, outSize - used, " ;ep=");
        bool first = true;
        for (int sq = 0; sq < NUM_SQUARES; sq++) {
            if (!bbTest(board->epTargets, sq)) continue;
            used += (size_t)snprintf(out + used, outSize - used, "%s%c%d",
                                     first ? "" : ",",
                                     'a' + squareFile(sq), squareRank(sq) + 1);
            first = false;
        }
    }

    if (VARIANT.rules.falconHunter) {
        used += (size_t)snprintf(out + used, outSize - used,
                                 " ;fh=%d%d%d%d;lm=%d,%d",
                                 board->fairyInHand[WHITE][0] ? 1 : 0,
                                 board->fairyInHand[WHITE][1] ? 1 : 0,
                                 board->fairyInHand[BLACK][0] ? 1 : 0,
                                 board->fairyInHand[BLACK][1] ? 1 : 0,
                                 board->lostMajors[WHITE], board->lostMajors[BLACK]);
    }
    if (VARIANT.rules.winCondition == WIN_THREE_CHECK) {
        used += (size_t)snprintf(out + used, outSize - used, " ;checks=%d%d",
                                 board->checkCount[WHITE], board->checkCount[BLACK]);
    }
    if (VARIANT.rules.duck) {
        if (board->duckSquare == SQ_NONE) {
            used += (size_t)snprintf(out + used, outSize - used, " ;duck=-");
        } else {
            used += (size_t)snprintf(out + used, outSize - used, " ;duck=%c%d",
                                     'a' + squareFile(board->duckSquare),
                                     squareRank(board->duckSquare) + 1);
        }
    }

    if (VARIANT.rules.crazyhouse) {
        bool anyHand = false;
        for (int color = 0; color < 2; color++)
            for (int type = 0; type < PIECE_TYPE_COUNT; type++)
                if (board->hand[color][type]) anyHand = true;
        if (anyHand) {
            used += (size_t)snprintf(out + used, outSize - used, " ;h=");
            for (int color = 0; color < 2; color++) {
                if (color) used += (size_t)snprintf(out + used, outSize - used, ",");
                for (int type = 0; type < PIECE_TYPE_COUNT; type++) {
                    char letter = pieceSpec(type)->letter;
                    for (int i = 0; i < board->hand[color][type]; i++)
                        used += (size_t)snprintf(out + used, outSize - used, "%c", letter);
                }
            }
        }
        if (!bbIsEmpty(board->promoted[WHITE]) || !bbIsEmpty(board->promoted[BLACK])) {
            used += (size_t)snprintf(out + used, outSize - used, ";pr=");
            bool first = true;
            for (int sq = 0; sq < NUM_SQUARES; sq++) {
                if (!bbTest(board->promoted[WHITE], sq)
                    && !bbTest(board->promoted[BLACK], sq)) continue;
                used += (size_t)snprintf(out + used, outSize - used, "%s%c%d",
                                         first ? "" : ",", 'a' + squareFile(sq),
                                         squareRank(sq) + 1);
                first = false;
            }
        }
    }

    if (VARIANT.rules.seirawan
        && (!board->seirawanInHand[WHITE][0] || !board->seirawanInHand[WHITE][1]
            || !board->seirawanInHand[BLACK][0] || !board->seirawanInHand[BLACK][1]
            || !bbIsEmpty(board->vacated[WHITE]) || !bbIsEmpty(board->vacated[BLACK]))) {
        unsigned wm = 0, bm = 0;
        for (int sq = 0; sq < NUM_SQUARES && sq < 32; sq++) {
            if (bbTest(board->vacated[WHITE], sq)) wm |= 1u << sq;
            if (bbTest(board->vacated[BLACK], sq)) bm |= 1u << sq;
        }
        used += (size_t)snprintf(out + used, outSize - used,
                                 " ;s=%d%d,%d%d;g=%x,%x",
                                 board->seirawanInHand[WHITE][0] ? 1 : 0,
                                 board->seirawanInHand[WHITE][1] ? 1 : 0,
                                 board->seirawanInHand[BLACK][0] ? 1 : 0,
                                 board->seirawanInHand[BLACK][1] ? 1 : 0, wm, bm);
    }

    if (VARIANT.rules.absorption) {
        bool any = false;
        for (int sq = 0; sq < NUM_SQUARES; sq++) {
            if (!board->absorbMask[sq]) continue;
            int type = board->squares[sq] == SQUARE_EMPTY
                ? -1 : pieceCodeType(board->squares[sq]);
            uint8_t base = type == PIECE_PAWN ? 1
                : type == PIECE_KNIGHT ? 2
                : type == PIECE_BISHOP ? 4
                : type == PIECE_ROOK ? 8
                : type == PIECE_QUEEN ? 12 : 0;
            if (board->absorbMask[sq] != base) any = true;
        }
        if (any) {
            used += (size_t)snprintf(out + used, outSize - used, " ;a=");
            bool first = true;
            for (int sq = 0; sq < NUM_SQUARES; sq++) {
                if (!board->absorbMask[sq]) continue;
                int type = board->squares[sq] == SQUARE_EMPTY
                    ? -1 : pieceCodeType(board->squares[sq]);
                uint8_t base = type == PIECE_PAWN ? 1
                    : type == PIECE_KNIGHT ? 2
                    : type == PIECE_BISHOP ? 4
                    : type == PIECE_ROOK ? 8
                    : type == PIECE_QUEEN ? 12 : 0;
                if (board->absorbMask[sq] == base) continue;
                used += (size_t)snprintf(out + used, outSize - used, "%s%c%d=%x",
                                         first ? "" : ",", 'a' + squareFile(sq),
                                         squareRank(sq) + 1, board->absorbMask[sq]);
                first = false;
            }
        }
    }

    if (VARIANT.rules.promotionPool) {
        bool anyPool = false;
        for (int color = 0; color < 2; color++)
            for (int type = 0; type < PIECE_TYPE_COUNT; type++)
                if (board->capturedPool[color][type]) anyPool = true;
        if (anyPool) used += (size_t)snprintf(out + used, outSize - used, " ;p=");
        for (int color = 0; anyPool && color < 2; color++) {
            if (color) used += (size_t)snprintf(out + used, outSize - used, ",");
            for (int type = 0; type < PIECE_TYPE_COUNT; type++)
                for (int i = 0; i < board->capturedPool[color][type]; i++)
                    used += (size_t)snprintf(out + used, outSize - used, "%c",
                                             pieceSpec(type)->letter);
        }
    }

    if (VARIANT.rules.stratomic
        && (board->lostMajors[WHITE] || board->lostMajors[BLACK])) {
        used += (size_t)snprintf(out + used, outSize - used, " ;lm=%d,%d",
                                 board->lostMajors[WHITE], board->lostMajors[BLACK]);
    }

    if (VARIANT.rules.musketeer) {
        used += (size_t)snprintf(out + used, outSize - used, " ;m=");
        for (int color = 0; color < 2; color++) {
            for (int slot = 0; slot < 2; slot++) {
                if (color != 0 || slot != 0)
                    used += (size_t)snprintf(out + used, outSize - used, ",");
                int type = board->musketeerType[color][slot];
                int gate = board->musketeerGate[color][slot];
                if (type == PIECE_NONE) {
                    used += (size_t)snprintf(out + used, outSize - used, "-");
                    continue;
                }
                char letter = pieceSpec(type)->letter;
                if (color == BLACK)
                    letter = (char)tolower((unsigned char)letter);
                if (gate == SQ_NONE)
                    used += (size_t)snprintf(out + used, outSize - used, "%c-", letter);
                else
                    used += (size_t)snprintf(out + used, outSize - used, "%c%c",
                                             letter, 'a' + gate);
            }
        }
    }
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

static uint64_t startRng = 0;

static uint64_t nextStartRandom(void) {
    if (startRng == 0) {
        startRng = (uint64_t)time(NULL) ^ ((uint64_t)clock() << 32)
                 ^ 0x9E3779B97F4A7C15ULL;
    }
    uint64_t x = startRng;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    startRng = x;
    return x * 0x2545F4914F6CDD1DULL;
}

static int randomBelow(int bound) {
    return bound <= 1 ? 0 : (int)(nextStartRandom() % (uint64_t)bound);
}

static char *appendText(char *out, size_t size, size_t *used, const char *text) {
    if (*used < size) {
        int n = snprintf(out + *used, size - *used, "%s", text);
        if (n > 0) *used += (size_t)n;
    }
    return out;
}

static Board startChess960(void) {
    char back[9];
    int squares[8] = { -1, -1, -1, -1, -1, -1, -1, -1 };

    int darkBishop = 1 + 2 * randomBelow(4);
    int lightBishop = 2 * randomBelow(4);
    squares[darkBishop] = PIECE_BISHOP;
    squares[lightBishop] = PIECE_BISHOP;

    int queenFile;
    do { queenFile = randomBelow(8); } while (squares[queenFile] != -1);
    squares[queenFile] = PIECE_QUEEN;

    for (int n = 0; n < 2; n++) {
        int file;
        do { file = randomBelow(8); } while (squares[file] != -1);
        squares[file] = PIECE_KNIGHT;
    }

    int remaining[3];
    int count = 0;
    for (int i = 0; i < 8; i++)
        if (squares[i] == -1) remaining[count++] = i;
    squares[remaining[0]] = PIECE_ROOK;
    squares[remaining[1]] = PIECE_KING;
    squares[remaining[2]] = PIECE_ROOK;

    int kingsideRook = remaining[2];
    int queensideRook = remaining[0];

    for (int i = 0; i < 8; i++) back[i] = pieceSpec(squares[i])->letter;
    back[8] = '\0';

    char fen[FEN_MAX];
    size_t used = 0;
    for (int rank = 7; rank >= 0; rank--) {
        if (rank == 7) {
            for (int i = 0; i < 8; i++) {
                char lower[2] = { (char)tolower((unsigned char)back[i]), '\0' };
                appendText(fen, sizeof(fen), &used, lower);
            }
        } else if (rank == 6) {
            appendText(fen, sizeof(fen), &used, "pppppppp");
        } else if (rank == 1) {
            appendText(fen, sizeof(fen), &used, "PPPPPPPP");
        } else if (rank == 0) {
            appendText(fen, sizeof(fen), &used, back);
        } else {
            appendText(fen, sizeof(fen), &used, "8");
        }
        if (rank > 0) appendText(fen, sizeof(fen), &used, "/");
    }
    char castling[8];
    snprintf(castling, sizeof(castling), "%c%c%c%c",
             (char)('A' + kingsideRook), (char)('A' + queensideRook),
             (char)('a' + kingsideRook), (char)('a' + queensideRook));
    char tail[64];
    snprintf(tail, sizeof(tail), " w %s - 0 1", castling);
    appendText(fen, sizeof(fen), &used, tail);

    Board board;
    char error[128];
    if (!parseFen(&board, fen, error, sizeof(error))) boardClear(&board);
    return board;
}

static Board startRandomArmy(void) {
    static const int defaultPool[] = {
        PIECE_PAWN, PIECE_KNIGHT, PIECE_BISHOP, PIECE_ROOK, PIECE_QUEEN
    };
    int pool[16];
    int poolCount = VARIANT.rules.randomPoolCount;
    for (int i = 0; i < poolCount && i < 16; i++)
        pool[i] = VARIANT.rules.randomPool[i];
    if (poolCount == 0) {
        poolCount = 5;
        for (int i = 0; i < poolCount; i++) pool[i] = defaultPool[i];
    }

    char white[9], black[9];
    for (int attempt = 0; attempt < 64; attempt++) {
        int whiteKing = randomBelow(8);
        int blackKing = randomBelow(8);
        for (int i = 0; i < 8; i++) {
            int wt = i == whiteKing ? PIECE_KING : pool[randomBelow(poolCount)];
            int bt = i == blackKing ? PIECE_KING : pool[randomBelow(poolCount)];
            white[i] = pieceSpec(wt)->letter;
            black[i] = (char)tolower((unsigned char)pieceSpec(bt)->letter);
        }
        white[8] = black[8] = '\0';

        char fen[FEN_MAX];
        snprintf(fen, sizeof(fen),
                 "%s/pppppppp/8/8/8/8/PPPPPPPP/%s w - - 0 1", black, white);
        Board board;
        char error[128];
        if (!parseFen(&board, fen, error, sizeof(error))) continue;
        if (inCheck(&board, WHITE) || inCheck(&board, BLACK)) continue;
        return board;
    }
    return boardFromFen(VARIANT.startFen);
}

static bool musketeerColumnsClash(int a, int b) {
    if (a == b) return true;
    if (a == 4 && (b == 0 || b == 7)) return true;
    if (b == 4 && (a == 0 || a == 7)) return true;
    return false;
}

Board boardStartMusketeerRandom(void) {
    static const int pool[] = {
        PIECE_LEOPARD, PIECE_CANNON, PIECE_UNICORN, PIECE_AMAZON,
        PIECE_CHANCELLOR, PIECE_ARCHBISHOP, PIECE_ELEPHANT, PIECE_HAWK,
        PIECE_FORTRESS, PIECE_SPIDER
    };
    int first = randomBelow(10);
    int second;
    do { second = randomBelow(10); } while (second == first);

    int w1 = randomBelow(8);
    int w2;
    int guard = 0;
    do { w2 = randomBelow(8); } while (musketeerColumnsClash(w1, w2) && ++guard < 64);
    int b1 = randomBelow(8);
    int b2;
    guard = 0;
    do { b2 = randomBelow(8); } while (musketeerColumnsClash(b1, b2) && ++guard < 64);

    int types[2] = { pool[first], pool[second] };
    char fen[FEN_MAX];
    snprintf(fen, sizeof(fen),
             "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1 ;m=%c%c,%c%c,%c%c,%c%c",
             pieceSpec(types[0])->letter, 'a' + w1,
             pieceSpec(types[1])->letter, 'a' + w2,
             (char)tolower((unsigned char)pieceSpec(types[0])->letter), 'a' + b1,
             (char)tolower((unsigned char)pieceSpec(types[1])->letter), 'a' + b2);
    return boardFromFen(fen);
}

Board boardStart(void) {
    switch (VARIANT.rules.startMode) {
        case START_CHESS960:
            return startChess960();
        case START_RANDOM_ARMY:
            return startRandomArmy();
        case START_FIXED:
        default:
            return boardFromFen(VARIANT.startFen);
    }
}
