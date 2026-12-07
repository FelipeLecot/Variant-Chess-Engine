#include "../fairy.h"

/*
 * Modern Chess (Gabriel Vicente Maura, 1968). 9x9.
 * Nine pawns and a prime minister (bishop + knight) on the queen's side of
 * the king. Standard two-square castling.
 */

const VariantDef VARIANT = {
    .name = "modern",
    .description = "Modern Chess 9x9 with a prime minister",
    .startFen = "rnbqkabnr/ppppppppp/9/9/9/9/9/PPPPPPPPP/RNBAKQBNR w KQkq - 0 1",

    .pieces = {
        [PIECE_PAWN] = FB_PAWN("pawn"),
        [PIECE_KNIGHT] = FB_LEAP("knight", 'N', 320, FB_LEAP_KNIGHT),
        [PIECE_BISHOP] = FB_RIDE("bishop", 'B', 330, 0x00F0),
        [PIECE_ROOK] = FB_RIDE("rook", 'R', 500, 0x000F),
        [PIECE_QUEEN] = FB_RIDE("queen", 'Q', 900, 0x00FF),
        [PIECE_KING] = FB_KING('K'),
        [PIECE_ARCHBISHOP] = FB_RIDE_LEAP("prime minister", 'A', 825, 0x00F0, FB_LEAP_KNIGHT)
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
        .startRank = { 1, 7 }, .promotionRank = { 8, 0 },
        .promotionTypes = { PIECE_QUEEN, PIECE_ROOK, PIECE_BISHOP, PIECE_KNIGHT,
                            PIECE_ARCHBISHOP },
        .promotionTypeCount = 5
    },

    .castling = {
        .enabled = true, .style = CASTLE_STYLE_CLASSIC,
        .kingCount = { 1, 1 },
        .kingHome = { { SQV(4, 0), SQ_NONE }, { SQV(4, 8), SQ_NONE } },
        .rookHome = { { { SQV(8, 0), SQV(0, 0) }, { SQ_NONE, SQ_NONE } },
                      { { SQV(8, 8), SQV(0, 8) }, { SQ_NONE, SQ_NONE } } },
        .rightBit = { { { CASTLE_WK, CASTLE_WQ }, { 0, 0 } },
                      { { CASTLE_BK, CASTLE_BQ }, { 0, 0 } } }
    }
};
