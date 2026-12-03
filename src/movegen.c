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
    move->castleSide = 0;
    move->castleKing = 0;
    move->castleRookFrom = SQUARE_EMPTY;
    move->score = 0;
    return count + 1;
}

static const PawnRules *pawnRulesFor(int movement) {
    return movement == MOVEMENT_BEROLINA_PAWN ? &VARIANT.berolinaPawns
                                              : &VARIANT.pawns;
}

static bool isPromotionRank(const PawnRules *rules, int color, int sq) {
    return squareRank(sq) == rules->promotionRank[color];
}

/* A pawn move either expands into one move per promotion choice or stays a
 * single ordinary move. */
static int addPawnMove(const Board *board, Move *moves, int count, int max,
                       int from, int to, int captured, int flags, int color,
                       const PawnRules *rules, int pawnType) {
    if (isPromotionRank(rules, color, to)) {
        for (int i = 0; i < rules->promotionTypeCount; i++) {
            count = addMove(moves, count, max, from, to, pawnType, captured,
                            rules->promotionTypes[i], flags | MOVE_PROMOTION);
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
            if (VARIANT.castling.style == CASTLE_STYLE_CHESS960) {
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

    if (!capturesOnly) count = generateCastling(board, moves, count, max);
    if (!capturesOnly) count = generateFalconHunterEntries(board, moves, count, max);

    return count;
}

bool kingPresent(const Board *board, int color) {
    for (int king = 0; king < MAX_KINGS; king++)
        if (board->kingSquare[color][king] != SQ_NONE) return true;
    return false;
}

bool moveIsLegal(const Board *board, const Move *move) {
    /* A king is never captured: checkmate ends the game first. This also keeps
     * search from removing a royal piece from a multi-king position. */
    if (move->captured == PIECE_KING) return false;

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

int gameStatus(const Board *board, int legalMoveCount) {
    uint8_t winCondition = VARIANT.rules.winCondition;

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

    if (insufficientMaterial(board)) return GAME_DRAW;
    return GAME_ON;
}
