#include "../fairy.h"

/*
 * Wildebeest Chess (R. Wayne Schmittberger, 1987). 11x10.
 *
 * Two camels and one wildebeest (camel + knight) per side. A pawn may advance
 * any distance while it stays in its own half of the board. Promotion is to a
 * queen or a wildebeest.
 */

const VariantDef VARIANT = {
    .name = "wildebeest",
    .description = "Wildebeest Chess 11x10 with camels and wildebeests",
    .startFen = "rnmmwkqbbnr/ppppppppppp/11/11/11/11/11/11/PPPPPPPPPPP/RNMMWKQBBNR w KQkq - 0 1",

    .pieces = {
        [PIECE_PAWN] = FB_PAWN("pawn"),
        [PIECE_KNIGHT] = FB_LEAP("knight", 'N', 320, FB_LEAP_KNIGHT),
        [PIECE_BISHOP] = FB_RIDE("bishop", 'B', 330, 0x00F0),
        [PIECE_ROOK] = FB_RIDE("rook", 'R', 500, 0x000F),
        [PIECE_QUEEN] = FB_RIDE("queen", 'Q', 900, 0x00FF),
        [PIECE_KING] = FB_KING('K'),
        [PIECE_CAMEL] = FB_LEAP("camel", 'M', 300, FB_LEAP_CAMEL),
        [PIECE_WILDEBEEST] = FB_LEAP("wildebeest", 'W', 600, FB_LEAP_WILDEBEEST)
    },

    .directions = { 8, FB_DIRECTIONS },
    .leapGroupCount = FB_LEAP_COUNT,
    .leapGroups = FB_LEAP_GROUPS,
    .rayGroupCount = 1,
    .rayGroups = FB_RAY_GROUPS,

    .pawns = {
        .doubleStep = false, .enPassant = true,
        .freeAdvance = true, .freeAdvanceMaxRank = { 4, 5 },
        .pushCount = { 1, 1 }, .pushDir = { { 0 }, { 1 } },
        .captureCount = { 2, 2 }, .captureDir = { { 4, 5 }, { 6, 7 } },
        .startRank = { 1, 8 }, .promotionRank = { 9, 0 },
        .promotionTypes = { PIECE_QUEEN, PIECE_WILDEBEEST },
        .promotionTypeCount = 2
    },

    .castling = {
        .enabled = true, .style = CASTLE_STYLE_CLASSIC, .customTargets = true,
        .kingCount = { 1, 1 },
        .kingHome = { { SQV(5, 0), SQ_NONE }, { SQV(5, 9), SQ_NONE } },
        .rookHome = { { { SQV(10, 0), SQV(0, 0) }, { SQ_NONE, SQ_NONE } },
                      { { SQV(10, 9), SQV(0, 9) }, { SQ_NONE, SQ_NONE } } },
        .rightBit = { { { CASTLE_WK, CASTLE_WQ }, { 0, 0 } },
                      { { CASTLE_BK, CASTLE_BQ }, { 0, 0 } } },
        .kingTo = { { { SQV(7, 0), SQV(3, 0) }, { SQ_NONE, SQ_NONE } },
                    { { SQV(7, 9), SQV(3, 9) }, { SQ_NONE, SQ_NONE } } },
        .rookTo = { { { SQV(6, 0), SQV(4, 0) }, { SQ_NONE, SQ_NONE } },
                    { { SQV(6, 9), SQV(4, 9) }, { SQ_NONE, SQ_NONE } } }
    }
};
