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
    if (pieceIsRoyal(type)) {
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
    if (pieceIsRoyal(type)) {
        int slot = kingSlotAt(board, color, sq);
        if (slot >= 0) board->kingSquare[color][slot] = SQ_NONE;
    }
}

/* Move a king while keeping its castling-right slot stable. */
static void moveKingRaw(Board *board, int color, int from, int to, int type) {
    int slot = kingSlotAt(board, color, from);
    removePieceRaw(board, from);
    addPieceRaw(board, to, color, type);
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
    /* Keep the selected type for pawn promotion; the gate is gone. */
    board->musketeerGate[color][slot] = SQ_NONE;
}

static void gateMusketeerAt(Board *board, int color, int file, int sq) {
    if (sq == SQ_NONE || board->squares[sq] != SQUARE_EMPTY) return;
    int slot = musketeerSlotAtFile(board, color, file);
    if (slot < 0) return;
    int type = board->musketeerType[color][slot];
    board->musketeerGate[color][slot] = SQ_NONE;
    addPieceRaw(board, sq, color, type);
}

void boardClear(Board *board) {
    memset(board, 0, sizeof(*board));
    memset(board->squares, SQUARE_EMPTY, sizeof(board->squares));
    board->turn = WHITE;
    board->epSquare = SQ_NONE;
    board->epVictimSquare = SQ_NONE;
    board->duckSquare = SQ_NONE;
    board->epTargets = bbEmptyValue();
    board->fullmoves = 1;
    board->seirawanInHand[WHITE][0] = 1;
    board->seirawanInHand[WHITE][1] = 1;
    board->seirawanInHand[BLACK][0] = 1;
    board->seirawanInHand[BLACK][1] = 1;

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
        if (pieceIsRoyal(type)) {
            int slot = firstFreeKingSlot(board, color);
            if (slot >= 0) board->kingSquare[color][slot] = (int16_t)sq;
        }
    }

    if (board->duckSquare != SQ_NONE) bbSetBit(&board->all, board->duckSquare);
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

/* Absorption: the capability mask of a plain piece. */
static uint8_t maskForType(int type) {
    switch (type) {
        case PIECE_PAWN: return 1;
        case PIECE_KNIGHT: return 2;
        case PIECE_BISHOP: return 4;
        case PIECE_ROOK: return 8;
        case PIECE_QUEEN: return 12;
        default: return 0;
    }
}

static Bitboard componentAttacks(Bitboard occupancy, const PieceMoveSpec *component,
                                 int color, int sq) {
    switch (component->movement) {
        case MOVEMENT_LEAPER:
        case MOVEMENT_KING:
            return leaperAttacks(component->leapGroup, sq);

        case MOVEMENT_RIDER:
            return riderAttacksRange(component->rayGroup, sq, component->rayMask,
                                     occupancy, component->maxRange);

        case MOVEMENT_CANNON:
            return cannonAttacks(component->rayGroup, sq, component->rayMask, occupancy);

        case MOVEMENT_DIRECTIONAL_RIDER: {
            Bitboard attack = riderAttacks(component->rayGroup, sq,
                                           component->forwardMask[color], occupancy);
            return bbOr(attack, riderAttacks(component->rayGroup, sq,
                                             component->backwardMask[color], occupancy));
        }

        case MOVEMENT_GRASSHOPPER:
            return grasshopperAttacks(component->rayGroup, sq, component->rayMask,
                                      occupancy);

        case MOVEMENT_NIGHTRIDER:
            return nightriderAttacks(component->leapGroup, sq, occupancy);

        case MOVEMENT_PAWN:
        case MOVEMENT_BEROLINA_PAWN:
        case MOVEMENT_SERGEANT_PAWN: {
            const PawnRules *rules = component->movement == MOVEMENT_BEROLINA_PAWN
                ? &VARIANT.berolinaPawns
                : (component->movement == MOVEMENT_SERGEANT_PAWN
                    ? &VARIANT.sergeantPawns : &VARIANT.pawns);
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

/* Attacks of one Absorption piece, built from its capability mask. */
static Bitboard absorbedAttacks(const Board *board, int type, int color, int sq,
                                Bitboard occupancy) {
    Bitboard attack = bbEmptyValue();
    uint8_t mask = board->absorbMask[sq];
    if (mask == 0) mask = maskForType(type);
    if (type == PIECE_KING) {
        PieceMoveSpec kingSpec;
        memset(&kingSpec, 0, sizeof(kingSpec));
        kingSpec.movement = MOVEMENT_KING;
        kingSpec.leapGroup = 1;
        attack = bbOr(attack, componentAttacks(occupancy, &kingSpec, color, sq));
    }
    for (int bit = 1; bit <= 8; bit <<= 1) {
        if (!(mask & bit)) continue;
        PieceMoveSpec masked;
        memset(&masked, 0, sizeof(masked));
        if (bit == 1) {
            masked.movement = MOVEMENT_PAWN;
        } else if (bit == 2) {
            masked.movement = MOVEMENT_LEAPER;
            masked.leapGroup = 0;
        } else if (bit == 4) {
            masked.movement = MOVEMENT_RIDER;
            masked.rayGroup = 0;
            masked.rayMask = 0x00F0;
        } else {
            masked.movement = MOVEMENT_RIDER;
            masked.rayGroup = 0;
            masked.rayMask = 0x000F;
        }
        attack = bbOr(attack, componentAttacks(occupancy, &masked, color, sq));
    }
    return attack;
}

/* Attacks of a piece of `type` on `sq`, from its PieceSpec components. */
static Bitboard specAttacks(int type, int color, int sq, Bitboard occupancy) {
    const PieceSpec *spec = pieceSpec(type);
    PieceMoveSpec primary = {
        .movement = spec->movement,
        .leapGroup = spec->leapGroup,
        .rayGroup = spec->rayGroup,
        .rayMask = spec->rayMask,
        .maxRange = spec->maxRange,
        .forwardMask = { spec->forwardMask[0], spec->forwardMask[1] },
        .backwardMask = { spec->backwardMask[0], spec->backwardMask[1] },
    };
    Bitboard attack = componentAttacks(occupancy, &primary, color, sq);
    for (int i = 0; i < spec->extraMoveCount; i++)
        attack = bbOr(attack, componentAttacks(occupancy, &spec->extraMoves[i], color, sq));
    return attack;
}

/*
 * Reverse attack tables, the generalized "super-piece" test.
 *
 * ATTACKERS[color][type][target] holds every square from which a piece of
 * that type and color attacks `target` on an empty board. Blockers only remove
 * attacks, so a real attacker must stand on one of these squares. For pure
 * leapers and pawns the set is exact. For the other kinds the candidate is
 * confirmed with its real attack set. The table is built by transposing the
 * forward attack sets, so directional pieces (pawns, falcon, hunter) are
 * handled without special cases.
 */
static Bitboard ATTACKERS[2][PIECE_TYPE_COUNT][NUM_SQUARES];
static bool ATTACK_IS_EXACT[PIECE_TYPE_COUNT];

static bool componentIgnoresBlockers(uint8_t movement) {
    return movement == MOVEMENT_LEAPER || movement == MOVEMENT_KING
        || movement == MOVEMENT_PAWN || movement == MOVEMENT_BEROLINA_PAWN
        || movement == MOVEMENT_SERGEANT_PAWN;
}

/* Every square a piece could attack on some board. Blockers only remove
 * rider and cannon attacks, so the empty board gives the superset. A
 * grasshopper needs a hurdle, so its superset is the full line instead. */
static Bitboard specReach(int type, int color, int sq) {
    const PieceSpec *spec = pieceSpec(type);
    Bitboard reach = specAttacks(type, color, sq, bbEmptyValue());
    if (spec->movement == MOVEMENT_GRASSHOPPER)
        reach = bbOr(reach, riderAttacks(spec->rayGroup, sq, spec->rayMask, bbEmptyValue()));
    for (int i = 0; i < spec->extraMoveCount; i++) {
        const PieceMoveSpec *extra = &spec->extraMoves[i];
        if (extra->movement == MOVEMENT_GRASSHOPPER)
            reach = bbOr(reach, riderAttacks(extra->rayGroup, sq, extra->rayMask,
                                             bbEmptyValue()));
    }
    return reach;
}

void initAttackTables(void) {
    memset(ATTACKERS, 0, sizeof(ATTACKERS));
    for (int type = 0; type < PIECE_TYPE_COUNT; type++) {
        const PieceSpec *spec = pieceSpec(type);
        ATTACK_IS_EXACT[type] = false;
        if (!spec->present) continue;

        bool exact = componentIgnoresBlockers(spec->movement);
        for (int i = 0; i < spec->extraMoveCount; i++)
            if (!componentIgnoresBlockers(spec->extraMoves[i].movement)) exact = false;
        ATTACK_IS_EXACT[type] = exact;

        for (int color = 0; color < 2; color++) {
            for (int from = 0; from < NUM_SQUARES; from++) {
                Bitboard reach = specReach(type, color, from);
                while (!bbIsEmpty(reach)) {
                    int target = bbLsb(reach);
                    bbClearBit(&reach, target);
                    bbSetBit(&ATTACKERS[color][type][target], from);
                }
            }
        }
    }
}

Bitboard attacksBy(const Board *board, int color) {
    Bitboard attack = bbEmptyValue();

    for (int type = 0; type < PIECE_TYPE_COUNT; type++) {
        if (!pieceSpec(type)->present) continue;
        if (VARIANT.rules.atomic && type == PIECE_KING) continue;

        Bitboard pieces = board->pieces[color][type];
        while (!bbIsEmpty(pieces)) {
            int sq = bbLsb(pieces);
            bbClearBit(&pieces, sq);
            attack = bbOr(attack, VARIANT.rules.absorption
                ? absorbedAttacks(board, type, color, sq, board->all)
                : specAttacks(type, color, sq, board->all));
        }
    }

    return attack;
}

bool isSquareAttacked(const Board *board, int sq, int color) {
    for (int type = 0; type < PIECE_TYPE_COUNT; type++) {
        if (!pieceSpec(type)->present) continue;
        if (VARIANT.rules.atomic && type == PIECE_KING) continue;

        Bitboard pieces = board->pieces[color][type];
        if (bbIsEmpty(pieces)) continue;

        /* Absorbed capabilities are per square, not per type. */
        if (VARIANT.rules.absorption) {
            while (!bbIsEmpty(pieces)) {
                int from = bbLsb(pieces);
                bbClearBit(&pieces, from);
                if (bbTest(absorbedAttacks(board, type, color, from, board->all), sq))
                    return true;
            }
            continue;
        }

        Bitboard candidates = bbAnd(pieces, ATTACKERS[color][type][sq]);
        if (bbIsEmpty(candidates)) continue;
        if (ATTACK_IS_EXACT[type]) return true;

        while (!bbIsEmpty(candidates)) {
            int from = bbLsb(candidates);
            bbClearBit(&candidates, from);
            if (bbTest(specAttacks(type, color, from, board->all), sq)) return true;
        }
    }
    return false;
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

static void removePieceAndTrack(Board *board, int sq) {
    int code = board->squares[sq];
    if (code == SQUARE_EMPTY) return;
    int color = pieceCodeColor(code);
    int type = pieceCodeType(code);
    if (type == PIECE_QUEEN || type == PIECE_ROOK || type == PIECE_BISHOP
        || type == PIECE_KNIGHT || type == PIECE_CHANCELLOR
        || type == PIECE_ARCHBISHOP || type == PIECE_AMAZON
        || type == PIECE_BEAR || type == PIECE_WILDEBEEST
        || type == PIECE_MISSILE) {
        board->lostMajors[color]++;
    }
    if (board->capturedPool[color][type] < 255) board->capturedPool[color][type]++;
    removePieceRaw(board, sq);
}

/* Atomic: the explosion destroys every non-pawn piece around the capture
 * square. Pawns are immune. */
static void atomicBlast(Board *board, int center) {
    for (int df = -1; df <= 1; df++) {
        for (int dr = -1; dr <= 1; dr++) {
            if (df == 0 && dr == 0) continue;
            int sq = stepSquare(center, df, dr);
            if (sq == SQ_NONE) continue;
            int code = board->squares[sq];
            if (code == SQUARE_EMPTY) continue;
            if (pieceCodeType(code) == PIECE_PAWN) continue;
            removePieceAndTrack(board, sq);
        }
    }
}

void makeMove(Board *board, const Move *move) {
    int us = board->turn;
    int them = opponent(us);
    int from = move->from;
    int to = move->to;
    int movingType = move->piece;
    int capturedType = move->captured;
    int movingKingSlot = pieceIsRoyal(movingType)
        ? kingSlotAt(board, us, from) : -1;
    bool wasInCheck = VARIANT.rules.musketeer && inCheck(board, us);

    /* Remove the state fields from the hash; they are re-added at the end. */
    board->hash ^= zobSideKey();
    board->hash ^= zobCastlingKey(board->castling);
    if (board->epSquare != SQ_NONE) board->hash ^= zobEpKey(board->epSquare);
    board->hash ^= zobStateKey(board);

    /* Reserve entry: falcon/hunter, or a Crazyhouse drop. The piece comes from
     * the hand, not from a square. */
    if (move->flags & MOVE_DROP) {
        addPieceRaw(board, to, us, movingType);
        if (movingType == PIECE_FALCON) board->fairyInHand[us][0] = 0;
        if (movingType == PIECE_HUNTER) board->fairyInHand[us][1] = 0;
        if (VARIANT.rules.crazyhouse && board->hand[us][movingType] > 0)
            board->hand[us][movingType]--;
        if (VARIANT.rules.absorption)
            board->absorbMask[to] = maskForType(movingType);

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

    /* A missile launch is not a move to the target: the missile is consumed
     * and every non-king piece in the 3x3 target area is destroyed. */
    if (move->flags & MOVE_LAUNCH) {
        removePieceAndTrack(board, from);
        for (int df = -1; df <= 1; df++) {
            for (int dr = -1; dr <= 1; dr++) {
                int sq = stepSquare(to, df, dr);
                if (sq == SQ_NONE) continue;
                int code = board->squares[sq];
                if (code == SQUARE_EMPTY) continue;
                if (pieceCodeType(code) == PIECE_KING) continue;
                removePieceAndTrack(board, sq);
            }
        }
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

    /* Captures. En passant captures a pawn that is not on the target square.
     * Cheskers captures every piece jumped over along the path. */
    uint8_t absorbed = 0;
    bool capturedPromoted = false;
    if (VARIANT.rules.cheskers && move->pathLen > 0) {
        int previous = from;
        for (int i = 0; i < move->pathLen; i++) {
            int landing = move->path[i];
            int midFile = (squareFile(previous) + squareFile(landing)) / 2;
            int midRank = (squareRank(previous) + squareRank(landing)) / 2;
            int mid = fileRankSquare(midFile, midRank);
            if (mid != SQ_NONE) removePieceAndTrack(board, mid);
            previous = landing;
        }
        int midFile = (squareFile(previous) + squareFile(to)) / 2;
        int midRank = (squareRank(previous) + squareRank(to)) / 2;
        int mid = fileRankSquare(midFile, midRank);
        if (mid != SQ_NONE) removePieceAndTrack(board, mid);
    } else if (move->flags & MOVE_ENPASSANT) {
        int capturedSq = board->epVictimSquare;
        if (capturedSq != SQ_NONE) {
            if (VARIANT.rules.crazyhouse) board->hand[us][PIECE_PAWN]++;
            removePieceAndTrack(board, capturedSq);
        }
    } else if (capturedType != PIECE_NONE) {
        capturedPromoted = bbTest(board->promoted[them], to);
        if (capturedPromoted) bbClearBit(&board->promoted[them], to);
        if (VARIANT.rules.absorption) absorbed = board->absorbMask[to];
        if (VARIANT.rules.crazyhouse) {
            int handType = capturedPromoted ? PIECE_PAWN : capturedType;
            if (board->hand[us][handType] < 255) board->hand[us][handType]++;
        }
        removePieceAndTrack(board, to);
    }

    if (move->flags & MOVE_CASTLE) {
        int side = move->castleSide ? 1 : 0;
        int rookFrom = move->castleRookFrom != SQUARE_EMPTY
            ? move->castleRookFrom
            : board->castlingRookHome[us][move->castleKing][side];
        int rookTo = VARIANT.castling.customTargets
            ? VARIANT.castling.rookTo[us][move->castleKing][side]
            : (side == 0 ? to - 1 : to + 1);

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
    } else if (pieceIsRoyal(movingType)) {
        moveKingRaw(board, us, from, to, movingType);
    } else {
        removePieceRaw(board, from);
        int placedType = (move->flags & MOVE_PROMOTION) ? move->promotion : movingType;
        addPieceRaw(board, to, us, placedType);
    }

    /* A promoted pawn keeps its promoted flag until it is captured. */
    if (VARIANT.rules.crazyhouse) {
        bool wasPromoted = bbTest(board->promoted[us], from);
        if ((move->flags & MOVE_PROMOTION)) wasPromoted = true;
        if (from != to && bbTest(board->promoted[us], from))
            bbClearBit(&board->promoted[us], from);
        if (from != to && wasPromoted) bbSetBit(&board->promoted[us], to);
    }

    /* Absorption: the capturing piece adds the victim's capabilities. */
    if (VARIANT.rules.absorption) {
        if (from != to) {
            uint8_t carried = board->absorbMask[from];
            if ((move->flags & MOVE_PROMOTION)) {
                /* Promotion replaces the pawn component with the chosen
                 * piece, keeping every other accumulated capability. */
                carried = (uint8_t)((carried & ~1u) | maskForType(move->promotion));
            }
            board->absorbMask[from] = 0;
            board->absorbMask[to] = (uint8_t)(carried | absorbed);
        }
    }

    /* Andernach: a capturing piece changes colour, except a king. */
    if (VARIANT.rules.andernach && capturedType != PIECE_NONE
        && !(move->flags & MOVE_ENPASSANT) && movingType != PIECE_KING) {
        int code = board->squares[to];
        if (code != SQUARE_EMPTY) {
            int placed = pieceCodeType(code);
            removePieceRaw(board, to);
            addPieceRaw(board, to, them, placed);
        }
    }

    /* Atomic: the capturing piece and every adjacent non-pawn are destroyed
     * by the explosion. */
    if (VARIANT.rules.atomic && capturedType != PIECE_NONE
        && !(move->flags & MOVE_ENPASSANT)) {
        removePieceAndTrack(board, to);
        atomicBlast(board, to);
    } else if (VARIANT.rules.atomic && (move->flags & MOVE_ENPASSANT)) {
        atomicBlast(board, to);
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

    /* Seirawan gating: the move may place one in-hand piece on the back-rank
     * square it just vacated. */
    if (VARIANT.rules.seirawan) {
        if (VARIANT.rules.gateMask[us] & (1u << squareFile(from))) {
            bbSetBit(&board->vacated[us], from);
        }
        if (move->gateType != PIECE_NONE && move->gateTo != SQUARE_EMPTY) {
            addPieceRaw(board, move->gateTo, us, move->gateType);
            if (move->gateType == PIECE_CHANCELLOR) board->seirawanInHand[us][0] = 0;
            if (move->gateType == PIECE_ARCHBISHOP) board->seirawanInHand[us][1] = 0;
        }
    }

    /* Grand Chess promotion spends a captured piece. */
    if (VARIANT.rules.promotionPool && (move->flags & MOVE_PROMOTION)) {
        if (board->capturedPool[us][move->promotion] > 0)
            board->capturedPool[us][move->promotion]--;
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

    /* Duck Chess: the duck is a neutral blocker. It lives only in `all`, so
     * neither side can capture it. */
    if (VARIANT.rules.duck) {
        if (board->duckSquare != SQ_NONE) bbClearBit(&board->all, board->duckSquare);
        if (move->duckTo != SQUARE_EMPTY) {
            board->duckSquare = (int8_t)move->duckTo;
            bbSetBit(&board->all, board->duckSquare);
        } else {
            board->duckSquare = SQ_NONE;
        }
    }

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
