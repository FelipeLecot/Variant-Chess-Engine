#include <stdlib.h>

#include "board.h"
#include "geometry.h"
#include "movegen.h"
#include "variant.h"

static int addMove(Move *moves, int count, int max,
                   int from, int to, int piece, int captured,
                   int promotion, int flags) {
    if (count >= max) return count;

    Move *move = &moves[count];
    move->from = (uint8_t)from;
    move->to = (uint8_t)to;
    move->piece = (uint8_t)piece;
    move->captured = (uint8_t)captured;
    move->promotion = (uint8_t)promotion;
    move->flags = (uint8_t)flags;
    move->score = 0;
    return count + 1;
}

static bool isPromotionRank(int color, int sq) {
    return squareRank(sq) == VARIANT.pawns.promotionRank[color];
}

/* A pawn move either expands into one move per promotion choice or stays a
 * single ordinary move. */
static int addPawnMove(Move *moves, int count, int max,
                       int from, int to, int captured, int flags, int color) {
    if (isPromotionRank(color, to)) {
        for (int i = 0; i < VARIANT.pawns.promotionTypeCount; i++) {
            count = addMove(moves, count, max, from, to, PIECE_PAWN, captured,
                            VARIANT.pawns.promotionTypes[i], flags | MOVE_PROMOTION);
        }
    } else {
        count = addMove(moves, count, max, from, to, PIECE_PAWN, captured,
                        PIECE_NONE, flags);
    }
    return count;
}

static int generatePawn(const Board *board, int from, int color,
                        Move *moves, int count, int max, bool capturesOnly) {
    int us = color;
    int them = opponent(us);
    int pushDir = VARIANT.pawns.pushDir[us];

    int one = stepDirection(from, pushDir);
    if (one != SQ_NONE && board->squares[one] == SQUARE_EMPTY) {
        bool promotes = isPromotionRank(us, one);
        if (!capturesOnly || promotes) {
            count = addPawnMove(moves, count, max, from, one, PIECE_NONE, 0, us);

            if (!capturesOnly && VARIANT.pawns.doubleStep
                && squareRank(from) == VARIANT.pawns.startRank[us]) {
                int two = stepDirection(one, pushDir);
                if (two != SQ_NONE && board->squares[two] == SQUARE_EMPTY) {
                    count = addMove(moves, count, max, from, two, PIECE_PAWN,
                                    PIECE_NONE, PIECE_NONE, MOVE_DOUBLE_PUSH);
                }
            }
        }
    }

    for (int d = 0; d < 2; d++) {
        int to = stepDirection(from, VARIANT.pawns.captureDir[us][d]);
        if (to == SQ_NONE) continue;

        int target = board->squares[to];
        if (target != SQUARE_EMPTY && pieceCodeColor(target) == them) {
            count = addPawnMove(moves, count, max, from, to,
                                pieceCodeType(target), MOVE_CAPTURE, us);
        } else if (VARIANT.pawns.enPassant && to == board->epSquare) {
            count = addPawnMove(moves, count, max, from, to,
                                PIECE_PAWN, MOVE_CAPTURE | MOVE_ENPASSANT, us);
        }
    }

    return count;
}

static int generateJumpMoves(const Board *board, int from, int color, int pieceType,
                             int leapGroup, Move *moves, int count, int max,
                             bool capturesOnly) {
    Bitboard targets = leaperAttacks(leapGroup, from);
    if (capturesOnly)
        targets = bbAnd(targets, board->occupancy[opponent(color)]);
    else
        targets = bbAndNot(targets, board->occupancy[color]);

    while (!bbIsEmpty(targets)) {
        int to = bbLsb(targets);
        bbClearBit(&targets, to);
        int captured = board->squares[to] == SQUARE_EMPTY
            ? PIECE_NONE : pieceCodeType(board->squares[to]);
        count = addMove(moves, count, max, from, to, pieceType, captured,
                        PIECE_NONE, captured != PIECE_NONE ? MOVE_CAPTURE : 0);
    }
    return count;
}

static int generateRider(const Board *board, int from, int color, int pieceType,
                         int rayGroup, uint16_t mask, Move *moves, int count, int max,
                         bool capturesOnly) {
    Bitboard targets = riderAttacks(rayGroup, from, mask, board->all);
    if (capturesOnly)
        targets = bbAnd(targets, board->occupancy[opponent(color)]);
    else
        targets = bbAndNot(targets, board->occupancy[color]);

    while (!bbIsEmpty(targets)) {
        int to = bbLsb(targets);
        bbClearBit(&targets, to);
        int captured = board->squares[to] == SQUARE_EMPTY
            ? PIECE_NONE : pieceCodeType(board->squares[to]);
        count = addMove(moves, count, max, from, to, pieceType, captured,
                        PIECE_NONE, captured != PIECE_NONE ? MOVE_CAPTURE : 0);
    }
    return count;
}

static int generateCannon(const Board *board, int from, int color, int pieceType,
                          int rayGroup, uint16_t mask, Move *moves, int count, int max,
                          bool capturesOnly) {
    Bitboard targets = cannonAttacks(rayGroup, from, mask, board->all);
    if (capturesOnly)
        targets = bbAnd(targets, board->occupancy[opponent(color)]);
    else
        targets = bbAndNot(targets, board->occupancy[color]);

    while (!bbIsEmpty(targets)) {
        int to = bbLsb(targets);
        bbClearBit(&targets, to);
        int captured = board->squares[to] == SQUARE_EMPTY
            ? PIECE_NONE : pieceCodeType(board->squares[to]);
        count = addMove(moves, count, max, from, to, pieceType, captured,
                        PIECE_NONE, captured != PIECE_NONE ? MOVE_CAPTURE : 0);
    }
    return count;
}

static int generateCastling(const Board *board, Move *moves, int count, int max) {
    if (!VARIANT.castling.enabled) return count;

    int us = board->turn;
    int them = opponent(us);
    int kingFrom = VARIANT.castling.kingHome[us];

    if (board->kingSquare[us] != kingFrom) return count;
    if (board->squares[kingFrom] == SQUARE_EMPTY
        || pieceCodeType(board->squares[kingFrom]) != PIECE_KING) return count;

    for (int side = 0; side < 2; side++) {
        if (!(board->castling & VARIANT.castling.rightBit[us][side])) continue;

        int rookFrom = VARIANT.castling.rookHome[us][side];
        int rookCode = board->squares[rookFrom];
        if (rookCode == SQUARE_EMPTY) continue;
        if (pieceCodeType(rookCode) != PIECE_ROOK) continue;
        if (pieceCodeColor(rookCode) != us) continue;

        int dir = (side == 0) ? 1 : -1;
        int kingTo = kingFrom + 2 * dir;

        /* The king and rook must be on the same rank, and the king must not
         * wrap onto another rank. */
        if (squareRank(kingTo) != squareRank(kingFrom)) continue;

        int distance = abs(squareFile(rookFrom) - squareFile(kingFrom));
        if (distance < 3) continue;

        /* Every square strictly between king and rook must be empty. This
         * covers both the king's path and the rook's path. */
        bool clear = true;
        for (int sq = kingFrom + dir; sq != rookFrom; sq += dir) {
            if (board->squares[sq] != SQUARE_EMPTY) { clear = false; break; }
        }
        if (!clear) continue;

        /* The king's destination must be empty too. This also rejects a
         * two-file castle where the king would land on the rook. */
        if (board->squares[kingTo] != SQUARE_EMPTY) continue;

        /* The king may not start in, pass through, or land in check. */
        bool safe = true;
        for (int sq = kingFrom; ; sq += dir) {
            if (isSquareAttacked(board, sq, them)) { safe = false; break; }
            if (sq == kingTo) break;
        }
        if (!safe) continue;

        count = addMove(moves, count, max, kingFrom, kingTo, PIECE_KING,
                        PIECE_NONE, PIECE_NONE, MOVE_CASTLE);
    }

    return count;
}

int generatePseudoMoves(const Board *board, Move *moves, int max, bool capturesOnly) {
    int us = board->turn;
    int count = 0;

    for (int type = 0; type < PIECE_TYPE_COUNT && count < max; type++) {
        const PieceSpec *spec = pieceSpec(type);
        if (!spec->present) continue;

        Bitboard pieces = board->pieces[us][type];
        while (!bbIsEmpty(pieces) && count < max) {
            int from = bbLsb(pieces);
            bbClearBit(&pieces, from);

            switch (spec->movement) {
                case MOVEMENT_PAWN:
                    count = generatePawn(board, from, us, moves, count, max, capturesOnly);
                    break;

                case MOVEMENT_LEAPER:
                    count = generateJumpMoves(board, from, us, type, spec->leapGroup,
                                              moves, count, max, capturesOnly);
                    break;

                case MOVEMENT_KING:
                    count = generateJumpMoves(board, from, us, type, spec->leapGroup,
                                              moves, count, max, capturesOnly);
                    break;

                case MOVEMENT_RIDER:
                    count = generateRider(board, from, us, type, spec->rayGroup,
                                          spec->rayMask, moves, count, max, capturesOnly);
                    break;

                case MOVEMENT_CANNON:
                    count = generateCannon(board, from, us, type, spec->rayGroup,
                                           spec->rayMask, moves, count, max, capturesOnly);
                    break;

                case MOVEMENT_NONE:
                default:
                    break;
            }
        }
    }

    if (!capturesOnly) count = generateCastling(board, moves, count, max);

    return count;
}

bool kingPresent(const Board *board, int color) {
    return board->kingSquare[color] != SQ_NONE;
}

bool moveIsLegal(const Board *board, const Move *move) {
    Board after = *board;
    makeMove(&after, move);
    return !inCheck(&after, board->turn);
}

int generateLegalMoves(Board *board, Move *moves, int max) {
    Move pseudo[MAX_MOVES];
    int pseudoCount = generatePseudoMoves(board, pseudo, MAX_MOVES, false);
    int count = 0;

    for (int i = 0; i < pseudoCount && count < max; i++) {
        if (moveIsLegal(board, &pseudo[i])) moves[count++] = pseudo[i];
    }
    return count;
}

int generateCaptureMoves(Board *board, Move *moves, int max) {
    Move pseudo[MAX_MOVES];
    int pseudoCount = generatePseudoMoves(board, pseudo, MAX_MOVES, true);
    int count = 0;

    for (int i = 0; i < pseudoCount && count < max; i++) {
        if (moveIsLegal(board, &pseudo[i])) moves[count++] = pseudo[i];
    }
    return count;
}

int gameResult(const Board *board) {
    if (board->halfmoves >= 100) return GAME_DRAW;

    int nonKing[2] = {0, 0};
    int minors[2] = {0, 0};
    int heavy[2] = {0, 0};

    for (int color = 0; color < 2; color++) {
        for (int type = 0; type < PIECE_TYPE_COUNT; type++) {
            if (type == PIECE_KING) continue;
            int n = bbPopcount(board->pieces[color][type]);
            if (!n) continue;
            nonKing[color] += n;
            if (type == PIECE_KNIGHT || type == PIECE_BISHOP || type == PIECE_ELEPHANT)
                minors[color] += n;
            else
                heavy[color] += n;
        }
    }

    /* K vs K, or K + one minor vs K. Deliberately conservative: pawning this
     * off as a draw only when it is safe avoids mislabeling a cannon, which
     * needs a screen to do anything, as insufficient material. */
    if (nonKing[WHITE] == 0 && nonKing[BLACK] == 0) return GAME_DRAW;
    if (heavy[WHITE] == 0 && heavy[BLACK] == 0
        && minors[WHITE] + minors[BLACK] <= 1) return GAME_DRAW;

    return GAME_ON;
}
