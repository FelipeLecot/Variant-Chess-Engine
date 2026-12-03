#include <stdio.h>
#include <string.h>

#include "board.h"
#include "geometry.h"
#include "variant.h"
#include "zobrist.h"

static int firstFreeKingSlot(const Board *board, int color) {
    for (int i = 0; i < MAX_KINGS; i++)
        if (board->kingSquare[color][i] == SQ_NONE) return i;
    return -1;
}

static int kingSlotAt(const Board *board, int color, int sq) {
    for (int i = 0; i < MAX_KINGS; i++)
        if (board->kingSquare[color][i] == sq) return i;
    return -1;
}

static void addPieceRaw(Board *board, int sq, int color, int type) {
    uint8_t code = (uint8_t)pieceCode(color, type);
    board->squares[sq] = code;
    bbSetBit(&board->pieces[color][type], sq);
    bbSetBit(&board->occupancy[color], sq);
    bbSetBit(&board->all, sq);
    board->hash ^= zobPieceKey(color, type, sq);
    if (type == PIECE_KING) {
        int slot = firstFreeKingSlot(board, color);
        if (slot >= 0) board->kingSquare[color][slot] = (int16_t)sq;
    }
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
    if (type == PIECE_KING) {
        int slot = kingSlotAt(board, color, sq);
        if (slot >= 0) board->kingSquare[color][slot] = SQ_NONE;
    }
}

/* Move a king while keeping its castling-right slot stable. */
static void moveKingRaw(Board *board, int color, int from, int to) {
    int slot = kingSlotAt(board, color, from);
    removePieceRaw(board, from);
    addPieceRaw(board, to, color, PIECE_KING);
    if (slot >= 0) {
        for (int i = 0; i < MAX_KINGS; i++)
            if (i != slot && board->kingSquare[color][i] == to)
                board->kingSquare[color][i] = SQ_NONE;
        board->kingSquare[color][slot] = (int16_t)to;
    }
}

static int musketeerSlotAtFile(const Board *board, int color, int file) {
    for (int slot = 0; slot < 2; slot++) {
        if (board->musketeerType[color][slot] != PIECE_NONE
            && board->musketeerGate[color][slot] == file)
            return slot;
    }
    return -1;
}

static void removeMusketeerAtFile(Board *board, int color, int file) {
    int slot = musketeerSlotAtFile(board, color, file);
    if (slot < 0) return;
    board->musketeerType[color][slot] = PIECE_NONE;
    board->musketeerGate[color][slot] = SQ_NONE;
}

static void gateMusketeerAt(Board *board, int color, int file, int sq) {
    if (sq == SQ_NONE || board->squares[sq] != SQUARE_EMPTY) return;
    int slot = musketeerSlotAtFile(board, color, file);
    if (slot < 0) return;
    int type = board->musketeerType[color][slot];
    board->musketeerType[color][slot] = PIECE_NONE;
    board->musketeerGate[color][slot] = SQ_NONE;
    addPieceRaw(board, sq, color, type);
}

void boardClear(Board *board) {
    memset(board, 0, sizeof(*board));
    memset(board->squares, SQUARE_EMPTY, sizeof(board->squares));
    board->turn = WHITE;
    board->epSquare = SQ_NONE;
    board->epVictimSquare = SQ_NONE;
    board->epTargets = bbEmptyValue();
    board->fullmoves = 1;

    for (int color = 0; color < 2; color++) {
        for (int king = 0; king < MAX_KINGS; king++) {
            board->kingSquare[color][king] = SQ_NONE;
            board->castlingKingHome[color][king] = VARIANT.castling.enabled
                ? VARIANT.castling.kingHome[color][king] : SQ_NONE;
            for (int side = 0; side < 2; side++) {
                board->castlingRookHome[color][king][side] = VARIANT.castling.enabled
                    ? VARIANT.castling.rookHome[color][king][side] : SQ_NONE;
            }
        }
        for (int slot = 0; slot < 2; slot++) {
            board->musketeerType[color][slot] = PIECE_NONE;
            board->musketeerGate[color][slot] = SQ_NONE;
        }
    }
}

void boardRecompute(Board *board) {
    for (int color = 0; color < 2; color++) {
        board->occupancy[color] = bbEmptyValue();
        for (int type = 0; type < PIECE_TYPE_COUNT; type++)
            board->pieces[color][type] = bbEmptyValue();
        for (int king = 0; king < MAX_KINGS; king++)
            board->kingSquare[color][king] = SQ_NONE;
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
        if (type == PIECE_KING) {
            int slot = firstFreeKingSlot(board, color);
            if (slot >= 0) board->kingSquare[color][slot] = (int16_t)sq;
        }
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
            return riderAttacksRange(component->rayGroup, sq, component->rayMask,
                                     board->all, component->maxRange);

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
                .maxRange = spec->maxRange,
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
    for (int king = 0; king < MAX_KINGS; king++) {
        int sq = board->kingSquare[color][king];
        if (sq != SQ_NONE && isSquareAttacked(board, sq, opponent(color)))
            return true;
    }
    return false;
}

/* Every square strictly between two squares on one straight/diagonal line.
 * Only multi-step pawn pushes call this, so the path is always connected. */
static Bitboard passedSquares(int from, int to) {
    Bitboard passed = bbEmptyValue();
    int fromFile = squareFile(from), fromRank = squareRank(from);
    int toFile = squareFile(to), toRank = squareRank(to);
    int df = (toFile > fromFile) - (toFile < fromFile);
    int dr = (toRank > fromRank) - (toRank < fromRank);
    if (df == 0 && dr == 0) return passed;

    for (int file = fromFile + df, rank = fromRank + dr;
         file != toFile || rank != toRank;
         file += df, rank += dr) {
        int sq = fileRankSquare(file, rank);
        if (sq != SQ_NONE) bbSetBit(&passed, sq);
    }
    return passed;
}

void makeMove(Board *board, const Move *move) {
    int us = board->turn;
    int them = opponent(us);
    int from = move->from;
    int to = move->to;
    int movingType = move->piece;
    int capturedType = move->captured;
    int movingKingSlot = movingType == PIECE_KING
        ? kingSlotAt(board, us, from) : -1;
    bool wasInCheck = VARIANT.rules.musketeer && inCheck(board, us);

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
        board->epTargets = bbEmptyValue();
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
        int rookFrom = move->castleRookFrom != SQUARE_EMPTY
            ? move->castleRookFrom
            : board->castlingRookHome[us][move->castleKing][side];
        int rookTo = kingside ? to - 1 : to + 1;

        /* Remove both pieces first so 960 swaps and zero-distance king moves
         * work even when origins and destinations overlap. */
        int slot = move->castleKing;
        removePieceRaw(board, from);
        if (rookFrom != SQ_NONE && rookFrom != from) removePieceRaw(board, rookFrom);
        addPieceRaw(board, to, us, PIECE_KING);
        for (int i = 0; i < MAX_KINGS; i++)
            if (i != slot && board->kingSquare[us][i] == to)
                board->kingSquare[us][i] = SQ_NONE;
        if (slot >= 0 && slot < MAX_KINGS) board->kingSquare[us][slot] = (int16_t)to;
        if (rookTo != SQ_NONE) addPieceRaw(board, rookTo, us, PIECE_ROOK);
    } else if (movingType == PIECE_KING) {
        moveKingRaw(board, us, from, to);
    } else {
        removePieceRaw(board, from);
        int placedType = (move->flags & MOVE_PROMOTION) ? move->promotion : movingType;
        addPieceRaw(board, to, us, placedType);
    }

    /* Castling-right updates. A right is lost when the king moves, when a rook
     * leaves its home square, or when a rook is captured on its home square. */
    uint16_t castling = board->castling;
    if (movingType == PIECE_KING) {
        int slot = (move->flags & MOVE_CASTLE) ? move->castleKing : movingKingSlot;
        if (slot >= 0 && slot < MAX_KINGS) {
            for (int side = 0; side < 2; side++)
                castling &= (uint16_t)~VARIANT.castling.rightBit[us][slot][side];
        }
    }
    if (movingType == PIECE_ROOK) {
        for (int king = 0; king < MAX_KINGS; king++)
            for (int side = 0; side < 2; side++)
                if (from == board->castlingRookHome[us][king][side])
                    castling &= (uint16_t)~VARIANT.castling.rightBit[us][king][side];
    }
    if (capturedType == PIECE_ROOK) {
        for (int king = 0; king < MAX_KINGS; king++)
            for (int side = 0; side < 2; side++)
                if (to == board->castlingRookHome[them][king][side])
                    castling &= (uint16_t)~VARIANT.castling.rightBit[them][king][side];
    }
    board->castling = castling;

    /* Musketeer gating. A stored piece enters on the back-rank square its gate
     * helper vacates; a gate helper captured before entry loses its stored
     * piece. Castling can vacate both the king and rook squares, but the setup
     * rules forbid storing one piece behind each. */
    if (VARIANT.rules.musketeer) {
        int homeRank = us == WHITE ? 0 : BOARD_RANKS - 1;
        int themHomeRank = them == WHITE ? 0 : BOARD_RANKS - 1;
        if (capturedType != PIECE_NONE && squareRank(to) == themHomeRank)
            removeMusketeerAtFile(board, them, squareFile(to));
        if (squareRank(from) == homeRank) {
            /* A king gate helper that moves out of check without capturing
             * the attacker loses its stored piece instead of gating. */
            if (movingType == PIECE_KING && wasInCheck && capturedType == PIECE_NONE)
                removeMusketeerAtFile(board, us, squareFile(from));
            else
                gateMusketeerAt(board, us, squareFile(from), from);
        }
        if ((move->flags & MOVE_CASTLE) && move->castleRookFrom != SQUARE_EMPTY
            && squareRank(move->castleRookFrom) == homeRank) {
            gateMusketeerAt(board, us, squareFile(move->castleRookFrom),
                            move->castleRookFrom);
        }
    }

    /* A multi-step pawn push can be captured en passant on any square it
     * crossed. The standard FEN field carries the first one; the rest live in
     * epTargets. */
    board->epSquare = SQ_NONE;
    board->epVictimSquare = SQ_NONE;
    board->epTargets = bbEmptyValue();
    if (move->flags & MOVE_DOUBLE_PUSH) {
        Bitboard passed = passedSquares(from, to);
        board->epTargets = passed;
        board->epVictimSquare = (int16_t)to;
        if (!bbIsEmpty(passed)) {
            board->epSquare = (int16_t)bbLsb(passed);
        } else {
            board->epSquare = (int16_t)((from + to) / 2);
        }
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
