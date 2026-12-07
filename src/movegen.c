#include <stdlib.h>
#include <string.h>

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
    move->castleSide = 0;
    move->castleKing = 0;
    move->castleRookFrom = SQUARE_EMPTY;
    move->duckTo = SQUARE_EMPTY;
    move->gateType = PIECE_NONE;
    move->gateTo = SQUARE_EMPTY;
    move->pathLen = 0;
    move->score = 0;
    return count + 1;
}

static const PawnRules *pawnRulesFor(int movement) {
    if (movement == MOVEMENT_BEROLINA_PAWN) return &VARIANT.berolinaPawns;
    if (movement == MOVEMENT_SERGEANT_PAWN) return &VARIANT.sergeantPawns;
    return &VARIANT.pawns;
}

static bool isPromotionRank(const PawnRules *rules, int color, int sq) {
    return squareRank(sq) == rules->promotionRank[color];
}

/* A pawn move either expands into one move per promotion choice or stays a
 * single ordinary move. */
static int addPawnMove(const Board *board, Move *moves, int count, int max,
                       int from, int to, int captured, int flags, int color,
                       const PawnRules *rules, int pawnType) {
    bool optionalRank = rules->optionalPromotion
        && squareRank(to) == rules->optionalPromotionRank[color];
    if (isPromotionRank(rules, color, to) || optionalRank) {
        if (VARIANT.rules.promotionPool) {
            bool any = false;
            for (int type = 0; type < PIECE_TYPE_COUNT; type++) {
                if (!pieceSpec(type)->present || type == PIECE_KING) continue;
                if (board->capturedPool[color][type] == 0) continue;
                any = true;
                count = addMove(moves, count, max, from, to, pawnType, captured,
                                type, flags | MOVE_PROMOTION);
            }
            if (!any) {
                count = addMove(moves, count, max, from, to, pawnType, captured,
                                PIECE_QUEEN, flags | MOVE_PROMOTION);
            }
        } else {
            for (int i = 0; i < rules->promotionTypeCount; i++) {
                /* Shared pawn rules may list a type this variant replaced
                 * (a queen in the amazon build). It cannot be placed. */
                if (!piecePresent(rules->promotionTypes[i])) continue;
                count = addMove(moves, count, max, from, to, pawnType, captured,
                                rules->promotionTypes[i], flags | MOVE_PROMOTION);
            }
        }
        if (optionalRank) {
            /* Grand Chess lets the pawn decline and promote later. */
            count = addMove(moves, count, max, from, to, pawnType, captured,
                            PIECE_NONE, flags);
        }
        if (VARIANT.rules.musketeer) {
            for (int slot = 0; slot < 2; slot++) {
                int type = board->musketeerType[color][slot];
                if (type == PIECE_NONE) continue;
                bool already = false;
                for (int i = 0; i < rules->promotionTypeCount; i++)
                    if (rules->promotionTypes[i] == type) already = true;
                if (!already) {
                    count = addMove(moves, count, max, from, to, pawnType, captured,
                                    type, flags | MOVE_PROMOTION);
                }
            }
        }
    } else {
        count = addMove(moves, count, max, from, to, pawnType, captured,
                        PIECE_NONE, flags);
    }
    return count;
}

static int generatePawn(const Board *board, int from, int color, int pieceType,
                        Move *moves, int count, int max, bool capturesOnly,
                        const PawnRules *rules) {
    int us = color;
    int them = opponent(us);

    for (int p = 0; p < rules->pushCount[us]; p++) {
        int pushDir = rules->pushDir[us][p];
        int one = stepDirection(from, pushDir);
        if (one == SQ_NONE || board->squares[one] != SQUARE_EMPTY) continue;
        if (VARIANT.rules.duck && one == board->duckSquare) continue;

        bool promotes = isPromotionRank(rules, us, one);
        if (capturesOnly && !promotes) continue;

        count = addPawnMove(board, moves, count, max, from, one, PIECE_NONE, 0, us,
                            rules, pieceType);

        int maxStep = rules->maxInitialStep
            ? rules->maxInitialStep
            : (rules->doubleStep ? 2 : 1);
        if (!capturesOnly && maxStep > 1
            && !(rules->noDoubleStepMask & (1u << us))
            && squareRank(from) == rules->startRank[us]) {
            int previous = one;
            for (int step = 2; step <= maxStep; step++) {
                int to = stepDirection(previous, pushDir);
                if (to == SQ_NONE || board->squares[to] != SQUARE_EMPTY) break;
                if (VARIANT.rules.duck && to == board->duckSquare) break;
                count = addMove(moves, count, max, from, to, pieceType,
                                PIECE_NONE, PIECE_NONE, MOVE_DOUBLE_PUSH);
                previous = to;
            }
        }
        /* Wildebeest: any distance, but the destination must stay in the
         * mover's own half. freeAdvanceMaxRank is the last rank the pawn may
         * reach in its push direction, so White counts up to it and Black
         * counts down to it. */
        if (!capturesOnly && rules->freeAdvance && !(rules->noDoubleStepMask & (1u << us))) {
            int forward = VARIANT.directions.deltas[pushDir][1];
            int previous = one;
            for (int step = 2; step < BOARD_RANKS; step++) {
                int to = stepDirection(previous, pushDir);
                if (to == SQ_NONE || board->squares[to] != SQUARE_EMPTY) break;
                int rank = squareRank(to);
                if (forward > 0 ? rank > rules->freeAdvanceMaxRank[us]
                                : rank < rules->freeAdvanceMaxRank[us]) break;
                if (VARIANT.rules.duck && to == board->duckSquare) break;
                count = addMove(moves, count, max, from, to, pieceType,
                                PIECE_NONE, PIECE_NONE, MOVE_DOUBLE_PUSH);
                previous = to;
            }
        }
    }

    for (int c = 0; c < rules->captureCount[us]; c++) {
        int to = stepDirection(from, rules->captureDir[us][c]);
        if (to == SQ_NONE) continue;

        int target = board->squares[to];
        if (VARIANT.rules.duck && to == board->duckSquare) continue;
        if (target != SQUARE_EMPTY && pieceCodeColor(target) == them) {
            count = addPawnMove(board, moves, count, max, from, to,
                                pieceCodeType(target), MOVE_CAPTURE, us, rules,
                                pieceType);
        } else if (rules->enPassant && bbTest(board->epTargets, to)
                   && board->epVictimSquare != SQ_NONE) {
            count = addPawnMove(board, moves, count, max, from, to,
                                PIECE_PAWN, MOVE_CAPTURE | MOVE_ENPASSANT, us, rules,
                                pieceType);
        }
    }

    return count;
}

static int addTargetMoves(const Board *board, int from, int color, int pieceType,
                          Bitboard targets, Move *moves, int count, int max,
                          bool capturesOnly) {
    if (capturesOnly)
        targets = bbAnd(targets, board->occupancy[opponent(color)]);
    else
        targets = bbAndNot(targets, board->occupancy[color]);

    while (!bbIsEmpty(targets)) {
        int to = bbLsb(targets);
        bbClearBit(&targets, to);
        if (VARIANT.rules.duck && to == board->duckSquare) continue;
        int captured = board->squares[to] == SQUARE_EMPTY
            ? PIECE_NONE : pieceCodeType(board->squares[to]);
        count = addMove(moves, count, max, from, to, pieceType, captured,
                        PIECE_NONE, captured != PIECE_NONE ? MOVE_CAPTURE : 0);
    }
    return count;
}

static int generateJumpMoves(const Board *board, int from, int color, int pieceType,
                             int leapGroup, Move *moves, int count, int max,
                             bool capturesOnly) {
    return addTargetMoves(board, from, color, pieceType,
                          leaperAttacks(leapGroup, from), moves, count, max,
                          capturesOnly);
}

static int generateRider(const Board *board, int from, int color, int pieceType,
                         int rayGroup, uint16_t mask, int maxRange,
                         Move *moves, int count, int max,
                         bool capturesOnly) {
    return addTargetMoves(board, from, color, pieceType,
                          riderAttacksRange(rayGroup, from, mask, board->all, maxRange),
                          moves, count, max, capturesOnly);
}

static int generateCannon(const Board *board, int from, int color, int pieceType,
                          int rayGroup, uint16_t mask, Move *moves, int count, int max,
                          bool capturesOnly) {
    return addTargetMoves(board, from, color, pieceType,
                          cannonAttacks(rayGroup, from, mask, board->all),
                          moves, count, max, capturesOnly);
}

static int generateDirectionalRider(const Board *board, int from, int color,
                                    int pieceType, int rayGroup,
                                    uint16_t forwardMask, uint16_t backwardMask,
                                    Move *moves, int count, int max,
                                    bool capturesOnly) {
    Bitboard targets = riderAttacks(rayGroup, from, forwardMask, board->all);
    targets = bbOr(targets, riderAttacks(rayGroup, from, backwardMask, board->all));
    return addTargetMoves(board, from, color, pieceType, targets, moves, count, max,
                          capturesOnly);
}

static int generateGrasshopper(const Board *board, int from, int color, int pieceType,
                               int rayGroup, uint16_t mask, Move *moves, int count,
                               int max, bool capturesOnly) {
    return addTargetMoves(board, from, color, pieceType,
                          grasshopperAttacks(rayGroup, from, mask, board->all),
                          moves, count, max, capturesOnly);
}

static int generateNightrider(const Board *board, int from, int color, int pieceType,
                              int leapGroup, Move *moves, int count, int max,
                              bool capturesOnly) {
    return addTargetMoves(board, from, color, pieceType,
                          nightriderAttacks(leapGroup, from, board->all),
                          moves, count, max, capturesOnly);
}

static int generateComponent(const Board *board, int from, int color, int pieceType,
                             const PieceMoveSpec *component, Move *moves, int count,
                             int max, bool capturesOnly) {
    switch (component->movement) {
        case MOVEMENT_PAWN:
        case MOVEMENT_BEROLINA_PAWN:
        case MOVEMENT_SERGEANT_PAWN:
            return generatePawn(board, from, color, pieceType, moves, count, max,
                                capturesOnly, pawnRulesFor(component->movement));

        case MOVEMENT_LEAPER:
        case MOVEMENT_KING:
            return generateJumpMoves(board, from, color, pieceType,
                                     component->leapGroup, moves, count, max,
                                     capturesOnly);

        case MOVEMENT_RIDER:
            return generateRider(board, from, color, pieceType, component->rayGroup,
                                 component->rayMask, component->maxRange, moves, count,
                                 max, capturesOnly);

        case MOVEMENT_CANNON:
            return generateCannon(board, from, color, pieceType, component->rayGroup,
                                  component->rayMask, moves, count, max, capturesOnly);

        case MOVEMENT_DIRECTIONAL_RIDER:
            return generateDirectionalRider(board, from, color, pieceType,
                                            component->rayGroup,
                                            component->forwardMask[color],
                                            component->backwardMask[color],
                                            moves, count, max, capturesOnly);

        case MOVEMENT_GRASSHOPPER:
            return generateGrasshopper(board, from, color, pieceType,
                                       component->rayGroup, component->rayMask,
                                       moves, count, max, capturesOnly);

        case MOVEMENT_NIGHTRIDER:
            return generateNightrider(board, from, color, pieceType,
                                      component->leapGroup, moves, count, max,
                                      capturesOnly);

        case MOVEMENT_NONE:
        default:
            return count;
    }
}

static int generateCastling(const Board *board, Move *moves, int count, int max) {
    if (!VARIANT.castling.enabled) return count;

    int us = board->turn;
    int them = opponent(us);
    int kingSlots = VARIANT.castling.kingCount[us];
    if (kingSlots > MAX_KINGS) kingSlots = MAX_KINGS;

    for (int king = 0; king < kingSlots; king++) {
        int kingFrom = board->castlingKingHome[us][king];
        int kingHome = board->kingSquare[us][king];

        if (kingFrom == SQ_NONE || kingHome != kingFrom) continue;
        if (board->squares[kingFrom] == SQUARE_EMPTY
            || pieceCodeType(board->squares[kingFrom]) != PIECE_KING) continue;

        int rank = squareRank(kingFrom);
        int kingFile = squareFile(kingFrom);

        for (int side = 0; side < 2; side++) {
            if (!(board->castling & VARIANT.castling.rightBit[us][king][side])) continue;

            int rookFrom = board->castlingRookHome[us][king][side];
            if (rookFrom == SQ_NONE) continue;
            int rookCode = board->squares[rookFrom];
            if (rookCode == SQUARE_EMPTY) continue;
            if (pieceCodeType(rookCode) != PIECE_ROOK) continue;
            if (pieceCodeColor(rookCode) != us) continue;
            if (squareRank(rookFrom) != rank) continue;

            int kingTo;
            int rookTo;
            if (VARIANT.castling.customTargets) {
                kingTo = VARIANT.castling.kingTo[us][king][side];
                rookTo = VARIANT.castling.rookTo[us][king][side];
                if (kingTo == SQ_NONE || rookTo == SQ_NONE) continue;
            } else if (VARIANT.castling.style == CASTLE_STYLE_CHESS960) {
                kingTo = fileRankSquare(side == 0 ? 6 : 2, rank);
                rookTo = fileRankSquare(side == 0 ? 5 : 3, rank);
            } else {
                int dir = side == 0 ? 1 : -1;
                kingTo = kingFrom + 2 * dir;
                if (kingTo < 0 || kingTo >= NUM_SQUARES
                    || squareRank(kingTo) != rank) continue;
                rookTo = kingFrom + dir;
                if (abs(squareFile(rookFrom) - kingFile) < 3) continue;
            }
            if (kingTo == SQ_NONE || rookTo == SQ_NONE) continue;

            /* Every square strictly between king and rook must be empty. */
            int rookFile = squareFile(rookFrom);
            int step = rookFile > kingFile ? 1 : -1;
            bool clear = true;
            for (int file = kingFile + step; file != rookFile; file += step) {
                if (board->squares[fileRankSquare(file, rank)] != SQUARE_EMPTY) {
                    clear = false;
                    break;
                }
            }
            if (!clear) continue;

            /* Destinations may be the king/rook origin, but nothing else. */
            int kingTarget = board->squares[kingTo];
            if (kingTarget != SQUARE_EMPTY
                && (kingTo != kingFrom && kingTo != rookFrom)) continue;
            int rookTarget = board->squares[rookTo];
            if (rookTarget != SQUARE_EMPTY
                && (rookTo != kingFrom && rookTo != rookFrom)) continue;

            /* The king may not start in, pass through, or land in check. The
             * castling rook's square may be crossed. */
            bool safe = true;
            int kingStep = kingTo > kingFrom ? 1 : (kingTo < kingFrom ? -1 : 0);
            for (int sq = kingFrom;; sq += kingStep) {
                if (sq != rookFrom && isSquareAttacked(board, sq, them)) {
                    safe = false;
                    break;
                }
                if (sq == kingTo) break;
            }
            if (!safe) continue;

            count = addMove(moves, count, max, kingFrom, kingTo, PIECE_KING,
                            PIECE_NONE, PIECE_NONE, MOVE_CASTLE);
            moves[count - 1].castleSide = (uint8_t)side;
            moves[count - 1].castleKing = (uint8_t)king;
            moves[count - 1].castleRookFrom = (uint8_t)rookFrom;
        }
    }

    return count;
}

static int generateFalconHunterEntries(const Board *board, Move *moves, int count,
                                       int max) {
    if (!VARIANT.rules.falconHunter) return count;

    int us = board->turn;
    int allowed = board->lostMajors[us];
    if (allowed > 2) allowed = 2;
    int entered = (1 - board->fairyInHand[us][0]) + (1 - board->fairyInHand[us][1]);
    if (entered >= allowed) return count;

    int homeRank = us == WHITE ? 0 : BOARD_RANKS - 1;
    static const int fairyTypes[2] = { PIECE_FALCON, PIECE_HUNTER };

    for (int f = 0; f < 2; f++) {
        if (!board->fairyInHand[us][f]) continue;
        for (int file = 0; file < BOARD_FILES; file++) {
            int to = fileRankSquare(file, homeRank);
            if (to == SQ_NONE || board->squares[to] != SQUARE_EMPTY) continue;
            count = addMove(moves, count, max, SQUARE_EMPTY, to, fairyTypes[f],
                            PIECE_NONE, PIECE_NONE, MOVE_DROP);
        }
    }

    return count;
}

static uint8_t movegenMaskForType(int type) {
    switch (type) {
        case PIECE_PAWN: return 1;
        case PIECE_KNIGHT: return 2;
        case PIECE_BISHOP: return 4;
        case PIECE_ROOK: return 8;
        case PIECE_QUEEN: return 12;
        default: return 0;
    }
}

/* Append a component described on the fly (Absorption capability masks). */
static int addMaskComponent(const Board *board, int from, int color, int type,
                            int bit, Move *moves, int count, int max,
                            bool capturesOnly) {
    if (bit == 1) {
        return generatePawn(board, from, color, type, moves, count, max,
                            capturesOnly, &VARIANT.pawns);
    }
    PieceMoveSpec spec;
    memset(&spec, 0, sizeof(spec));
    if (bit == 2) {
        spec.movement = MOVEMENT_LEAPER;
        spec.leapGroup = 0; /* knight */
    } else if (bit == 4) {
        spec.movement = MOVEMENT_RIDER;
        spec.rayGroup = 0;
        spec.rayMask = 0x00F0;
    } else {
        spec.movement = MOVEMENT_RIDER;
        spec.rayGroup = 0;
        spec.rayMask = 0x000F;
    }
    return generateComponent(board, from, color, type, &spec, moves, count, max,
                             capturesOnly);
}

static int addCrazyhouseDrops(const Board *board, Move *moves, int count, int max) {
    if (!VARIANT.rules.crazyhouse) return count;
    int us = board->turn;
    int promotionRank = VARIANT.pawns.promotionRank[WHITE];

    for (int type = 0; type < PIECE_TYPE_COUNT; type++) {
        if (board->hand[us][type] == 0) continue;
        if (!pieceSpec(type)->present) continue;
        for (int sq = 0; sq < NUM_SQUARES; sq++) {
            if (board->squares[sq] != SQUARE_EMPTY) continue;
            if (VARIANT.rules.duck && sq == board->duckSquare) continue;
            if (type == PIECE_PAWN) {
                int rank = squareRank(sq);
                if (rank == 0 || rank == BOARD_RANKS - 1) continue;
            }
            count = addMove(moves, count, max, SQUARE_EMPTY, sq, type,
                            PIECE_NONE, PIECE_NONE, MOVE_DROP);
        }
    }

    /* A dropped pawn on its second rank may still use the initial double
     * step, so record it as unmoved. The engine has no per-piece moved flag;
     * the pawn push generator only checks the rank. */
    (void)promotionRank;
    return count;
}

static int addStratomicLaunches(const Board *board, Move *moves, int count, int max) {
    if (!VARIANT.rules.stratomic) return count;
    int us = board->turn;
    int them = opponent(us);
    if (board->lostMajors[WHITE] + board->lostMajors[BLACK] == 0) return count;

    for (int sq = 0; sq < NUM_SQUARES; sq++) {
        int code = board->squares[sq];
        if (code == SQUARE_EMPTY || pieceCodeColor(code) != us
            || pieceCodeType(code) != PIECE_MISSILE) continue;
        if (isSquareAttacked(board, sq, them)) continue;
        for (int target = 0; target < NUM_SQUARES; target++) {
            count = addMove(moves, count, max, sq, target, PIECE_MISSILE,
                            PIECE_NONE, PIECE_NONE, MOVE_LAUNCH);
        }
    }
    return count;
}

static int addSeirawanGates(const Board *board, Move *moves, int count, int max) {
    if (!VARIANT.rules.seirawan) return count;
    int us = board->turn;
    int base = count;
    for (int i = 0; i < base && count < max; i++) {
        const Move *move = &moves[i];
        if (move->flags & (MOVE_DROP | MOVE_LAUNCH)) continue;
        if (move->piece == PIECE_PAWN) continue;
        if (!(VARIANT.rules.gateMask[us] & (1u << squareFile(move->from)))) continue;
        if (bbTest(board->vacated[us], move->from)) continue;

        for (int slot = 0; slot < 2; slot++) {
            if (!board->seirawanInHand[us][slot]) continue;
            int type = slot == 0 ? PIECE_CHANCELLOR : PIECE_ARCHBISHOP;
            if (!pieceSpec(type)->present) continue;
            if (count >= max) return count;
            moves[count] = *move;
            moves[count].gateType = (uint8_t)type;
            moves[count].gateTo = move->from;
            count++;
        }
    }
    return count;
}

/* Cheskers jump chains. */
static int cheskersJumps(const Board *board, int origin, int at, int color, int type,
                         bool man, Bitboard removed, uint8_t *path, int pathLen,
                         Move *moves, int count, int max) {
    static const int8_t DIAG[4][2] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
    int forward = color == WHITE ? 1 : -1;
    bool any = false;

    for (int d = 0; d < 4; d++) {
        int df = DIAG[d][0], dr = DIAG[d][1];
        if (man && dr != forward) continue;
        int mid = stepSquare(at, df, dr);
        if (mid == SQ_NONE) continue;
        if (bbTest(removed, mid)) continue;
        int code = board->squares[mid];
        if (code == SQUARE_EMPTY || pieceCodeColor(code) == color) continue;
        int land = stepSquare(mid, df, dr);
        if (land == SQ_NONE || board->squares[land] != SQUARE_EMPTY) continue;

        any = true;
        Bitboard next = removed;
        bbSetBit(&next, mid);
        uint8_t nextPath[12];
        for (int i = 0; i < pathLen && i < 12; i++) nextPath[i] = path[i];
        if (pathLen < 12) nextPath[pathLen] = (uint8_t)land;
        count = cheskersJumps(board, origin, land, color, type, man, next,
                              nextPath, pathLen + 1, moves, count, max);
    }

    if (!any && pathLen > 0) {
        int finalSq = path[pathLen - 1];
        int promotion = PIECE_NONE;
        bool promote = man && squareRank(finalSq) == VARIANT.pawns.promotionRank[color];
        int choices[3] = { PIECE_KING, PIECE_BISHOP, PIECE_CAMEL };
        int n = promote ? 3 : 1;
        for (int i = 0; i < n && count < max; i++) {
            promotion = promote ? choices[i] : PIECE_NONE;
            count = addMove(moves, count, max, origin, finalSq, type,
                            PIECE_PAWN, promotion,
                            MOVE_CAPTURE | (promote ? MOVE_PROMOTION : 0));
            Move *m = &moves[count - 1];
            m->pathLen = (uint8_t)(pathLen - 1);
            for (int j = 0; j < pathLen - 1 && j < 8; j++) m->path[j] = path[j];
        }
    }
    return count;
}

static int generateCheskers(const Board *board, Move *moves, int max, bool capturesOnly) {
    int us = board->turn;
    int count = 0;
    static const int8_t DIAG[4][2] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
    int forward = us == WHITE ? 1 : -1;

    /* Forced capture: if any jump exists, only jump chains are legal. */
    bool haveJump = false;
    for (int type = 0; type < PIECE_TYPE_COUNT && !haveJump; type++) {
        if (type != PIECE_PAWN && type != PIECE_KING) continue;
        Bitboard pieces = board->pieces[us][type];
        while (!bbIsEmpty(pieces) && !haveJump) {
            int sq = bbLsb(pieces);
            bbClearBit(&pieces, sq);
            for (int d = 0; d < 4 && !haveJump; d++) {
                int df = DIAG[d][0], dr = DIAG[d][1];
                if (type == PIECE_PAWN && dr != forward) continue;
                int mid = stepSquare(sq, df, dr);
                if (mid == SQ_NONE) continue;
                int code = board->squares[mid];
                if (code == SQUARE_EMPTY || pieceCodeColor(code) == us) continue;
                int land = stepSquare(mid, df, dr);
                if (land != SQ_NONE && board->squares[land] == SQUARE_EMPTY)
                    haveJump = true;
            }
        }
    }

    if (haveJump) {
        for (int type = 0; type < PIECE_TYPE_COUNT; type++) {
            if (type != PIECE_PAWN && type != PIECE_KING) continue;
            Bitboard pieces = board->pieces[us][type];
            while (!bbIsEmpty(pieces) && count < max) {
                int sq = bbLsb(pieces);
                bbClearBit(&pieces, sq);
                uint8_t path[12];
                count = cheskersJumps(board, sq, sq, us, type, type == PIECE_PAWN,
                                      bbEmptyValue(), path, 0, moves, count, max);
            }
        }
        return count;
    }
    if (capturesOnly) return count;

    for (int type = 0; type < PIECE_TYPE_COUNT && count < max; type++) {
        if (!pieceSpec(type)->present) continue;
        Bitboard pieces = board->pieces[us][type];
        while (!bbIsEmpty(pieces) && count < max) {
            int sq = bbLsb(pieces);
            bbClearBit(&pieces, sq);

            if (type == PIECE_PAWN || type == PIECE_KING) {
                for (int d = 0; d < 4; d++) {
                    int df = DIAG[d][0], dr = DIAG[d][1];
                    if (type == PIECE_PAWN && dr != forward) continue;
                    int to = stepSquare(sq, df, dr);
                    if (to == SQ_NONE || board->squares[to] != SQUARE_EMPTY) continue;
                    if (type == PIECE_PAWN
                        && squareRank(to) == VARIANT.pawns.promotionRank[us]) {
                        int choices[3] = { PIECE_KING, PIECE_BISHOP, PIECE_CAMEL };
                        for (int i = 0; i < 3; i++)
                            count = addMove(moves, count, max, sq, to, type, PIECE_NONE,
                                            choices[i], MOVE_PROMOTION);
                    } else {
                        count = addMove(moves, count, max, sq, to, type, PIECE_NONE,
                                        PIECE_NONE, 0);
                    }
                }
            } else if (type == PIECE_BISHOP) {
                count = addTargetMoves(board, sq, us, type,
                                       riderAttacks(0, sq, 0x00F0, board->all),
                                       moves, count, max, false);
            } else if (type == PIECE_CAMEL) {
                count = addTargetMoves(board, sq, us, type, leaperAttacks(2, sq),
                                       moves, count, max, false);
            }
        }
    }
    return count;
}

static int generateBaseMoves(const Board *board, Move *moves, int max, bool capturesOnly) {
    int us = board->turn;
    int count = 0;

    for (int type = 0; type < PIECE_TYPE_COUNT && count < max; type++) {
        const PieceSpec *spec = pieceSpec(type);
        if (!spec->present) continue;

        Bitboard pieces = board->pieces[us][type];
        while (!bbIsEmpty(pieces) && count < max) {
            int from = bbLsb(pieces);
            bbClearBit(&pieces, from);

            if (VARIANT.rules.absorption) {
                uint8_t mask = board->absorbMask[from];
                if (mask == 0) mask = movegenMaskForType(type);
                if (type == PIECE_KING) {
                    PieceMoveSpec kingSpec;
                    memset(&kingSpec, 0, sizeof(kingSpec));
                    kingSpec.movement = MOVEMENT_KING;
                    kingSpec.leapGroup = 1;
                    count = generateComponent(board, from, us, type, &kingSpec,
                                              moves, count, max, capturesOnly);
                }
                for (int bit = 1; bit <= 8 && count < max; bit <<= 1) {
                    if (!(mask & bit)) continue;
                    count = addMaskComponent(board, from, us, type, bit, moves,
                                             count, max, capturesOnly);
                }
                continue;
            }

            PieceMoveSpec primary = {
                .movement = spec->movement,
                .leapGroup = spec->leapGroup,
                .rayGroup = spec->rayGroup,
                .rayMask = spec->rayMask,
                .maxRange = spec->maxRange,
                .forwardMask = { spec->forwardMask[0], spec->forwardMask[1] },
                .backwardMask = { spec->backwardMask[0], spec->backwardMask[1] },
            };
            count = generateComponent(board, from, us, type, &primary, moves,
                                      count, max, capturesOnly);

            for (int i = 0; i < spec->extraMoveCount && count < max; i++) {
                count = generateComponent(board, from, us, type,
                                          &spec->extraMoves[i], moves, count, max,
                                          capturesOnly);
            }
        }
    }

    /* Atomic: a king can never capture, because the explosion would destroy
     * its own king. */
    if (VARIANT.rules.atomic) {
        int kept = 0;
        for (int i = 0; i < count; i++) {
            if (moves[i].piece == PIECE_KING && moves[i].captured != PIECE_NONE)
                continue;
            if (moves[i].piece == PIECE_KING
                && (moves[i].flags & MOVE_ENPASSANT)) continue;
            moves[kept++] = moves[i];
        }
        count = kept;
    }

    if (!capturesOnly) count = generateCastling(board, moves, count, max);
    if (!capturesOnly) count = generateFalconHunterEntries(board, moves, count, max);
    if (!capturesOnly) count = addCrazyhouseDrops(board, moves, count, max);
    if (!capturesOnly) count = addStratomicLaunches(board, moves, count, max);
    if (!capturesOnly) count = addSeirawanGates(board, moves, count, max);

    return count;
}

int generatePseudoMoves(const Board *board, Move *moves, int max, bool capturesOnly) {
    if (VARIANT.rules.cheskers) return generateCheskers(board, moves, max, capturesOnly);

    if (!VARIANT.rules.duck) {
        return generateBaseMoves(board, moves, max, capturesOnly);
    }

    Move base[MAX_MOVES];
    int baseCount = generateBaseMoves(board, base, MAX_MOVES, capturesOnly);
    int count = 0;
    for (int i = 0; i < baseCount && count < max; i++) {
        Board after = *board;
        makeMove(&after, &base[i]);
        for (int sq = 0; sq < NUM_SQUARES && count < max; sq++) {
            if (after.squares[sq] != SQUARE_EMPTY) continue;
            if (sq == after.duckSquare) continue;
            moves[count] = base[i];
            moves[count].duckTo = (uint8_t)sq;
            count++;
        }
    }
    return count;
}

bool kingPresent(const Board *board, int color) {
    for (int king = 0; king < MAX_KINGS; king++)
        if (board->kingSquare[color][king] != SQ_NONE) return true;
    return false;
}

bool moveIsLegal(const Board *board, const Move *move) {
    /* Kings are ordinary targets only in the capture-the-king modes. */
    if (move->captured == PIECE_KING && !VARIANT.rules.captureKing) return false;

    Board after = *board;
    makeMove(&after, move);

    if (VARIANT.rules.atomic) {
        if (!kingPresent(&after, opponent(board->turn))) return true;
        if (!kingPresent(&after, board->turn)) return false;
        return !inCheck(&after, board->turn);
    }

    /* Antichess and Cheskers have no check: a move may expose or leave the
     * king attacked, because it is not royal. */
    if (VARIANT.rules.winCondition == WIN_ANTICHESS
        || VARIANT.rules.winCondition == WIN_ALL_KINGS) {
        return true;
    }

    if (!VARIANT.rules.kingless[board->turn] && !kingPresent(&after, board->turn))
        return false;

    return !inCheck(&after, board->turn);
}

static bool moveCaptures(const Move *move) {
    return move->captured != PIECE_NONE || (move->flags & MOVE_ENPASSANT);
}

int generateLegalMoves(Board *board, Move *moves, int max) {
    Move pseudo[MAX_MOVES];
    int pseudoCount = generatePseudoMoves(board, pseudo, MAX_MOVES, false);
    int count = 0;

    for (int i = 0; i < pseudoCount && count < max; i++) {
        if (moveIsLegal(board, &pseudo[i])) moves[count++] = pseudo[i];
    }

    /* Antichess: if any capture is legal, only captures are legal. */
    if (VARIANT.rules.forcedCapture) {
        int captures = 0;
        for (int i = 0; i < count; i++)
            if (moveCaptures(&moves[i])) captures++;
        if (captures > 0) {
            int kept = 0;
            for (int i = 0; i < count; i++)
                if (moveCaptures(&moves[i])) moves[kept++] = moves[i];
            count = kept;
        }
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

static bool insufficientMaterial(const Board *board) {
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

    if (nonKing[WHITE] == 0 && nonKing[BLACK] == 0) return true;
    if (heavy[WHITE] == 0 && heavy[BLACK] == 0
        && minors[WHITE] + minors[BLACK] <= 1) return true;
    return false;
}

int gameResult(const Board *board) {
    if (board->halfmoves >= 100) return GAME_DRAW;
    if (insufficientMaterial(board)) return GAME_DRAW;
    return GAME_ON;
}

static int pieceCount(const Board *board, int color) {
    int total = 0;
    for (int type = 0; type < PIECE_TYPE_COUNT; type++)
        total += bbPopcount(board->pieces[color][type]);
    return total;
}

static int kingCount(const Board *board, int color) {
    int total = 0;
    for (int king = 0; king < MAX_KINGS; king++)
        if (board->kingSquare[color][king] != SQ_NONE) total++;
    return total;
}

int gameStatus(const Board *board, int legalMoveCount) {
    uint8_t winCondition = VARIANT.rules.winCondition;

    if (winCondition == WIN_ATOMIC) {
        if (!kingPresent(board, WHITE)) return BLACK_WIN;
        if (!kingPresent(board, BLACK)) return WHITE_WIN;
        if (board->halfmoves >= 100) return GAME_DRAW;
        if (legalMoveCount == 0) return GAME_DRAW;
        return GAME_ON;
    }

    if (winCondition == WIN_ANTICHESS) {
        /* A player wins by losing every piece, or by being stalemated. */
        if (pieceCount(board, WHITE) == 0) return WHITE_WIN;
        if (pieceCount(board, BLACK) == 0) return BLACK_WIN;
        if (legalMoveCount == 0)
            return board->turn == WHITE ? WHITE_WIN : BLACK_WIN;
        if (board->halfmoves >= 100) return GAME_DRAW;
        return GAME_ON;
    }

    if (winCondition == WIN_ALL_KINGS) {
        if (kingCount(board, WHITE) == 0) return BLACK_WIN;
        if (kingCount(board, BLACK) == 0) return WHITE_WIN;
        if (legalMoveCount == 0)
            return board->turn == WHITE ? BLACK_WIN : WHITE_WIN;
        if (board->halfmoves >= 100) return GAME_DRAW;
        return GAME_ON;
    }

    if (winCondition == WIN_THREE_CHECK) {
        if (board->checkCount[WHITE] >= 3) return WHITE_WIN;
        if (board->checkCount[BLACK] >= 3) return BLACK_WIN;
    }

    if (winCondition == WIN_KING_OF_THE_HILL) {
        int lowFile = BOARD_FILES / 2 - 1;
        int highFile = BOARD_FILES / 2;
        int lowRank = BOARD_RANKS / 2 - 1;
        int highRank = BOARD_RANKS / 2;
        for (int king = 0; king < MAX_KINGS; king++) {
            int whiteKing = board->kingSquare[WHITE][king];
            int blackKing = board->kingSquare[BLACK][king];
            if (whiteKing != SQ_NONE) {
                int f = squareFile(whiteKing), r = squareRank(whiteKing);
                if ((f == lowFile || f == highFile)
                    && (r == lowRank || r == highRank)) return WHITE_WIN;
            }
            if (blackKing != SQ_NONE) {
                int f = squareFile(blackKing), r = squareRank(blackKing);
                if ((f == lowFile || f == highFile)
                    && (r == lowRank || r == highRank)) return BLACK_WIN;
            }
        }
    }

    if (winCondition == WIN_ELIMINATION && VARIANT.rules.eliminationWinner >= 0) {
        int winner = VARIANT.rules.eliminationWinner;
        int victim = opponent(winner);
        int victimPieces = 0;
        for (int type = 0; type < PIECE_TYPE_COUNT; type++)
            victimPieces += bbPopcount(board->pieces[victim][type]);
        if (victimPieces == 0) return winner == WHITE ? WHITE_WIN : BLACK_WIN;

        /* A kingless side with no moves does not stalemate; it loses. */
        if (legalMoveCount == 0 && board->turn == victim
            && VARIANT.rules.kingless[victim]) {
            return winner == WHITE ? WHITE_WIN : BLACK_WIN;
        }
    }

    if (board->halfmoves >= 100) return GAME_DRAW;

    if (legalMoveCount == 0) {
        if (inCheck(board, board->turn))
            return board->turn == WHITE ? BLACK_WIN : WHITE_WIN;
        return GAME_DRAW;
    }

    if (winCondition != WIN_ANTICHESS && insufficientMaterial(board))
        return GAME_DRAW;
    return GAME_ON;
}
