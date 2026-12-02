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
    board->epVictimSquare = SQ_NONE;
    board->kingSquare[WHITE] = SQ_NONE;
    board->kingSquare[BLACK] = SQ_NONE;
    board->fullmoves = 1;

    for (int color = 0; color < 2; color++) {
        board->castlingKingHome[color] = VARIANT.castling.enabled
            ? VARIANT.castling.kingHome[color] : SQ_NONE;
        for (int side = 0; side < 2; side++) {
            board->castlingRookHome[color][side] = VARIANT.castling.enabled
                ? VARIANT.castling.rookHome[color][side] : SQ_NONE;
        }
    }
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
    hash ^= zobStateKey(board);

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

static Bitboard componentAttacks(const Board *board, const PieceMoveSpec *component,
                                 int color, int sq) {
    switch (component->movement) {
        case MOVEMENT_LEAPER:
        case MOVEMENT_KING:
            return leaperAttacks(component->leapGroup, sq);

        case MOVEMENT_RIDER:
            return riderAttacks(component->rayGroup, sq, component->rayMask, board->all);

        case MOVEMENT_CANNON:
            return cannonAttacks(component->rayGroup, sq, component->rayMask, board->all);

        case MOVEMENT_DIRECTIONAL_RIDER: {
            Bitboard attack = riderAttacks(component->rayGroup, sq,
                                           component->forwardMask[color], board->all);
            return bbOr(attack, riderAttacks(component->rayGroup, sq,
                                             component->backwardMask[color], board->all));
        }

        case MOVEMENT_GRASSHOPPER:
            return grasshopperAttacks(component->rayGroup, sq, component->rayMask,
                                      board->all);

        case MOVEMENT_NIGHTRIDER:
            return nightriderAttacks(component->leapGroup, sq, board->all);

        case MOVEMENT_PAWN:
        case MOVEMENT_BEROLINA_PAWN: {
            const PawnRules *rules = component->movement == MOVEMENT_BEROLINA_PAWN
                ? &VARIANT.berolinaPawns : &VARIANT.pawns;
            Bitboard attack = bbEmptyValue();
            for (int d = 0; d < rules->captureCount[color]; d++) {
                int to = stepDirection(sq, rules->captureDir[color][d]);
                if (to != SQ_NONE) bbSetBit(&attack, to);
            }
            return attack;
        }

        case MOVEMENT_NONE:
        default:
            return bbEmptyValue();
    }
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

            PieceMoveSpec primary = {
                .movement = spec->movement,
                .leapGroup = spec->leapGroup,
                .rayGroup = spec->rayGroup,
                .rayMask = spec->rayMask,
                .forwardMask = { spec->forwardMask[0], spec->forwardMask[1] },
                .backwardMask = { spec->backwardMask[0], spec->backwardMask[1] },
            };
            attack = bbOr(attack, componentAttacks(board, &primary, color, sq));
            for (int i = 0; i < spec->extraMoveCount; i++) {
                attack = bbOr(attack, componentAttacks(board, &spec->extraMoves[i],
                                                       color, sq));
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
    board->hash ^= zobStateKey(board);

    /* Falcon/hunter entry: the piece comes from the reserve, not a square. */
    if (move->flags & MOVE_DROP) {
        addPieceRaw(board, to, us, movingType);
        if (movingType == PIECE_FALCON) board->fairyInHand[us][0] = 0;
        if (movingType == PIECE_HUNTER) board->fairyInHand[us][1] = 0;

        board->epSquare = SQ_NONE;
        board->epVictimSquare = SQ_NONE;
        board->halfmoves++;
        if (us == BLACK) board->fullmoves++;
        board->turn = (uint8_t)them;
        board->hash ^= zobCastlingKey(board->castling);
        board->hash ^= zobStateKey(board);
        return;
    }

    /* Captures. En passant captures a pawn that is not on the target square. */
    if (move->flags & MOVE_ENPASSANT) {
        int capturedSq = board->epVictimSquare;
        if (capturedSq != SQ_NONE) removePieceRaw(board, capturedSq);
    } else if (capturedType != PIECE_NONE) {
        if (capturedType == PIECE_QUEEN || capturedType == PIECE_ROOK
            || capturedType == PIECE_BISHOP || capturedType == PIECE_KNIGHT) {
            board->lostMajors[them]++;
        }
        removePieceRaw(board, to);
    }

    if (move->flags & MOVE_CASTLE) {
        int side = move->castleSide ? 1 : 0;
        int kingside = side == 0;
        int rookFrom = board->castlingRookHome[us][side];
        int rookTo = kingside ? to - 1 : to + 1;

        /* Remove both pieces first so 960 swaps and zero-distance king moves
         * work even when origins and destinations overlap. */
        removePieceRaw(board, from);
        if (rookFrom != SQ_NONE && rookFrom != from) removePieceRaw(board, rookFrom);
        addPieceRaw(board, to, us, PIECE_KING);
        if (rookTo != SQ_NONE) addPieceRaw(board, rookTo, us, PIECE_ROOK);
    } else {
        removePieceRaw(board, from);
        int placedType = (move->flags & MOVE_PROMOTION) ? move->promotion : movingType;
        addPieceRaw(board, to, us, placedType);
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
            if (from == board->castlingRookHome[us][side])
                castling &= (uint8_t)~VARIANT.castling.rightBit[us][side];
    }
    if (capturedType == PIECE_ROOK) {
        for (int side = 0; side < 2; side++)
            if (to == board->castlingRookHome[them][side])
                castling &= (uint8_t)~VARIANT.castling.rightBit[them][side];
    }
    board->castling = castling;

    /* En-passant target is the skipped square after a double push. */
    board->epSquare = SQ_NONE;
    board->epVictimSquare = SQ_NONE;
    if (move->flags & MOVE_DOUBLE_PUSH) {
        board->epSquare = (int8_t)((from + to) / 2);
        board->epVictimSquare = (int8_t)to;
    }

    bool pawnMove = (movingType == PIECE_PAWN || movingType == PIECE_BEROLINA);
    bool capture = (capturedType != PIECE_NONE) || (move->flags & MOVE_ENPASSANT);
    board->halfmoves = (pawnMove || capture) ? 0 : (uint16_t)(board->halfmoves + 1);
    if (us == BLACK) board->fullmoves++;

    board->turn = (uint8_t)them;

    /* Three-check counters are updated after the side to move changes. */
    if (VARIANT.rules.threeCheck && inCheck(board, board->turn)) {
        board->checkCount[us]++;
    }

    board->hash ^= zobCastlingKey(board->castling);
    if (board->epSquare != SQ_NONE) board->hash ^= zobEpKey(board->epSquare);
    board->hash ^= zobStateKey(board);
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
