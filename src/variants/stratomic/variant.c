#include "../fairy.h"

/*
 * Stratomic (Robert Montay-Marsais, 1972). 10x10.
 *
 * The army sits on rank 1 with a Nuclea (missile) on each wing. Pawns promote
 * on rank 8 (rank 1 for Black), and may promote to a missile. A missile moves
 * one step like a king. Once a non-pawn has been captured, a missile that is
 * not under attack may launch at any square: the 3x3 area is destroyed except
 * for kings, and the missile is consumed.
 */

const VariantDef VARIANT = {
    .name = "stratomic",
    .description = "Stratomic: 10x10 chess with nuclear missiles",
    .startFen = "10/xrbnqkbnrx/pppppppppp/10/10/10/10/PPPPPPPPPP/XRBNQKBNRX/10 w KQkq - 0 1",

    .pieces = {
        [PIECE_PAWN] = FB_PAWN("pawn"),
        [PIECE_KNIGHT] = FB_LEAP("knight", 'N', 320, FB_LEAP_KNIGHT),
        [PIECE_BISHOP] = FB_RIDE("bishop", 'B', 330, 0x00F0),
        [PIECE_ROOK] = FB_RIDE("rook", 'R', 500, 0x000F),
        [PIECE_QUEEN] = FB_RIDE("queen", 'Q', 900, 0x00FF),
        [PIECE_KING] = FB_KING('K'),
        [PIECE_MISSILE] = {
            .name = "nuclea", .present = true, .letter = 'X', .value = 400,
            .movement = MOVEMENT_KING, .leapGroup = FB_LEAP_KING
        }
    },

    .directions = { 8, FB_DIRECTIONS },
    .leapGroupCount = FB_LEAP_COUNT,
    .leapGroups = FB_LEAP_GROUPS,
    .rayGroupCount = 1,
    .rayGroups = FB_RAY_GROUPS,

    .pawns = {
        .doubleStep = true, .enPassant = true, .maxInitialStep = 2,
        .pushCount = { 1, 1 }, .pushDir = { { 0 }, { 1 } },
        .captureCount = { 2, 2 }, .captureDir = { { 4, 5 }, { 6, 7 } },
        .startRank = { 2, 7 }, .promotionRank = { 7, 0 },
        .promotionTypes = { PIECE_QUEEN, PIECE_ROOK, PIECE_BISHOP, PIECE_KNIGHT,
                            PIECE_MISSILE },
        .promotionTypeCount = 5
    },

    .castling = {
        .enabled = true, .style = CASTLE_STYLE_CLASSIC, .customTargets = true,
        .kingCount = { 1, 1 },
        .kingHome = { { SQV(5, 0), SQ_NONE }, { SQV(5, 9), SQ_NONE } },
        .rookHome = { { { SQV(8, 0), SQV(1, 0) }, { SQ_NONE, SQ_NONE } },
                      { { SQV(8, 9), SQV(1, 9) }, { SQ_NONE, SQ_NONE } } },
        .rightBit = { { { CASTLE_WK, CASTLE_WQ }, { 0, 0 } },
                      { { CASTLE_BK, CASTLE_BQ }, { 0, 0 } } },
        .kingTo = { { { SQV(7, 0), SQV(3, 0) }, { SQ_NONE, SQ_NONE } },
                    { { SQV(7, 9), SQV(3, 9) }, { SQ_NONE, SQ_NONE } } },
        .rookTo = { { { SQV(6, 0), SQV(4, 0) }, { SQ_NONE, SQ_NONE } },
                    { { SQV(6, 9), SQV(4, 9) }, { SQ_NONE, SQ_NONE } } }
    },

    .rules = { .stratomic = true }
};
