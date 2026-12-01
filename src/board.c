#include <stdio.h>
#include <string.h>

#include "board.h"
#include "geometry.h"
#include "variant.h"
#include "zobrist.h"

static void addPieceRaw(Board *board, int sq, int color, int type) {
    uint8_t code = (uint8_t)pieceCode(color, type);
    board->squares[sq] = code;
    bbSetBit(&board->pieces[color][type], sq);
    bbSetBit(&board->occupancy[color], sq);
    bbSetBit(&board->all, sq);
    board->hash ^= zobPieceKey(color, type, sq);
    if (type == PIECE_KING) board->kingSquare[color] = (int8_t)sq;
}

static void removePieceRaw(Board *board, int sq) {
    uint8_t code = board->squares[sq];
    if (code == SQUARE_EMPTY) return;

    int color = pieceCodeColor(code);
    int type = pieceCodeType(code);

    board->squares[sq] = SQUARE_EMPTY;
    bbClearBit(&board->pieces[color][type], sq);
    bbClearBit(&board->occupancy[color], sq);
    bbClearBit(&board->all, sq);
    board->hash ^= zobPieceKey(color, type, sq);
    if (type == PIECE_KING) board->kingSquare[color] = SQ_NONE;
}

void boardClear(Board *board) {
    memset(board, 0, sizeof(*board));
    memset(board->squares, SQUARE_EMPTY, sizeof(board->squares));
    board->turn = WHITE;
    board->epSquare = SQ_NONE;
    board->kingSquare[WHITE] = SQ_NONE;
    board->kingSquare[BLACK] = SQ_NONE;
    board->fullmoves = 1;
}

void boardRecompute(Board *board) {
    for (int color = 0; color < 2; color++) {
        board->occupancy[color] = bbEmptyValue();
        for (int type = 0; type < PIECE_TYPE_COUNT; type++)
            board->pieces[color][type] = bbEmptyValue();
        board->kingSquare[color] = SQ_NONE;
    }
    board->all = bbEmptyValue();
    board->hash = 0;

    for (int sq = 0; sq < NUM_SQUARES; sq++) {
        uint8_t code = board->squares[sq];
        if (code == SQUARE_EMPTY) continue;

        int color = pieceCodeColor(code);
        int type = pieceCodeType(code);
        bbSetBit(&board->pieces[color][type], sq);
        bbSetBit(&board->occupancy[color], sq);
        bbSetBit(&board->all, sq);
        if (type == PIECE_KING) board->kingSquare[color] = (int8_t)sq;
    }

    board->hash = boardComputeHash(board);
}

uint64_t boardComputeHash(const Board *board) {
    uint64_t hash = 0;

    for (int sq = 0; sq < NUM_SQUARES; sq++) {
        uint8_t code = board->squares[sq];
        if (code == SQUARE_EMPTY) continue;
        hash ^= zobPieceKey(pieceCodeColor(code), pieceCodeType(code), sq);
    }

    if (board->turn == BLACK) hash ^= zobSideKey();
    hash ^= zobCastlingKey(board->castling);
    if (board->epSquare != SQ_NONE) hash ^= zobEpKey(board->epSquare);

    return hash;
}

int boardPieceAt(const Board *board, int sq) {
    if (sq < 0 || sq >= NUM_SQUARES) return SQUARE_EMPTY;
    return board->squares[sq];
}

int boardPieceColor(const Board *board, int sq) {
    uint8_t code = board->squares[sq];
    return code == SQUARE_EMPTY ? -1 : pieceCodeColor(code);
}

int boardPieceType(const Board *board, int sq) {
    uint8_t code = board->squares[sq];
    return code == SQUARE_EMPTY ? -1 : pieceCodeType(code);
}

void boardPutPiece(Board *board, int sq, int color, int type) {
    if (board->squares[sq] != SQUARE_EMPTY) removePieceRaw(board, sq);
    addPieceRaw(board, sq, color, type);
}

void boardRemovePiece(Board *board, int sq) {
    removePieceRaw(board, sq);
}

Bitboard attacksBy(const Board *board, int color) {
    Bitboard attack = bbEmptyValue();

    for (int type = 0; type < PIECE_TYPE_COUNT; type++) {
        const PieceSpec *spec = pieceSpec(type);
        if (!spec->present) continue;

        Bitboard pieces = board->pieces[color][type];
        while (!bbIsEmpty(pieces)) {
            int sq = bbLsb(pieces);
            bbClearBit(&pieces, sq);

            switch (spec->movement) {
                case MOVEMENT_LEAPER:
                case MOVEMENT_KING:
                    attack = bbOr(attack, leaperAttacks(spec->leapGroup, sq));
                    break;

                case MOVEMENT_RIDER:
                    attack = bbOr(attack, riderAttacks(spec->rayGroup, sq,
                                                       spec->rayMask, board->all));
                    break;

                case MOVEMENT_CANNON:
                    attack = bbOr(attack, cannonAttacks(spec->rayGroup, sq,
                                                        spec->rayMask, board->all));
                    break;

                case MOVEMENT_PAWN: {
                    for (int d = 0; d < 2; d++) {
                        int to = stepDirection(sq, VARIANT.pawns.captureDir[color][d]);
                        if (to != SQ_NONE) bbSetBit(&attack, to);
                    }
                    break;
                }

                case MOVEMENT_NONE:
                default:
                    break;
            }
        }
    }

    return attack;
}

bool isSquareAttacked(const Board *board, int sq, int color) {
    return bbTest(attacksBy(board, color), sq);
}

bool inCheck(const Board *board, int color) {
    int king = board->kingSquare[color];
    if (king == SQ_NONE) return false;
    return isSquareAttacked(board, king, opponent(color));
}

void makeMove(Board *board, const Move *move) {
    int us = board->turn;
    int them = opponent(us);
    int from = move->from;
    int to = move->to;
    int movingType = move->piece;
    int capturedType = move->captured;

    /* Remove the state fields from the hash; they are re-added at the end. */
    board->hash ^= zobSideKey();
    board->hash ^= zobCastlingKey(board->castling);
    if (board->epSquare != SQ_NONE) board->hash ^= zobEpKey(board->epSquare);

    /* Captures. En passant captures a pawn that is not on the target square. */
    if (move->flags & MOVE_ENPASSANT) {
        int capturedSq = stepDirection(to, VARIANT.pawns.pushDir[them]);
        if (capturedSq != SQ_NONE) removePieceRaw(board, capturedSq);
    } else if (capturedType != PIECE_NONE) {
        removePieceRaw(board, to);
    }

    /* The moving piece, with promotion applied on arrival. */
    removePieceRaw(board, from);
    int placedType = (move->flags & MOVE_PROMOTION) ? move->promotion : movingType;
    addPieceRaw(board, to, us, placedType);

    /* Castling also moves the rook: it lands on the square the king crossed. */
    if (move->flags & MOVE_CASTLE) {
        int kingside = squareFile(to) > squareFile(from);
        int side = kingside ? 0 : 1;
        int rookFrom = VARIANT.castling.rookHome[us][side];
        int rookTo = kingside ? to - 1 : to + 1;
        removePieceRaw(board, rookFrom);
        addPieceRaw(board, rookTo, us, PIECE_ROOK);
    }

    /* Castling-right updates. A right is lost when the king moves, when a rook
     * leaves its home square, or when a rook is captured on its home square. */
    uint8_t castling = board->castling;
    if (movingType == PIECE_KING) {
        castling &= (uint8_t)~(VARIANT.castling.rightBit[us][0]
                             | VARIANT.castling.rightBit[us][1]);
    }
    if (movingType == PIECE_ROOK) {
        for (int side = 0; side < 2; side++)
            if (from == VARIANT.castling.rookHome[us][side])
                castling &= (uint8_t)~VARIANT.castling.rightBit[us][side];
    }
    if (capturedType == PIECE_ROOK) {
        for (int side = 0; side < 2; side++)
            if (to == VARIANT.castling.rookHome[them][side])
                castling &= (uint8_t)~VARIANT.castling.rightBit[them][side];
    }
    board->castling = castling;

    /* En-passant target is the skipped square after a double push. */
    board->epSquare = SQ_NONE;
    if (move->flags & MOVE_DOUBLE_PUSH) {
        int skipped = stepDirection(from, VARIANT.pawns.pushDir[us]);
        if (skipped != SQ_NONE) board->epSquare = (int8_t)skipped;
    }

    bool pawnMove = (movingType == PIECE_PAWN);
    bool capture = (capturedType != PIECE_NONE) || (move->flags & MOVE_ENPASSANT);
    board->halfmoves = (pawnMove || capture) ? 0 : (uint16_t)(board->halfmoves + 1);
    if (us == BLACK) board->fullmoves++;

    board->turn = (uint8_t)them;

    board->hash ^= zobCastlingKey(board->castling);
    if (board->epSquare != SQ_NONE) board->hash ^= zobEpKey(board->epSquare);
}

int boardCountPieces(const Board *board, int color, int type) {
    return bbPopcount(board->pieces[color][type]);
}

void printBoard(const Board *board) {
    for (int rank = BOARD_RANKS - 1; rank >= 0; rank--) {
        printf("%2d ", rank + 1);
        for (int file = 0; file < BOARD_FILES; file++) {
            int sq = fileRankSquare(file, rank);
            int code = board->squares[sq];
            if (code == SQUARE_EMPTY) {
                putchar('.');
            } else {
                char c = pieceSpec(pieceCodeType(code))->letter;
                putchar(pieceCodeColor(code) == WHITE ? c : (char)(c - 'A' + 'a'));
            }
            putchar(' ');
        }
        putchar('\n');
    }
    printf("   ");
    for (int file = 0; file < BOARD_FILES; file++)
        printf("%c ", 'a' + file);
    putchar('\n');
    printf("Turn: %s  Castling: %u  EP: %d  Halfmoves: %u  Fullmoves: %u\n",
           board->turn == WHITE ? "white" : "black", board->castling,
           board->epSquare, board->halfmoves, board->fullmoves);
}
