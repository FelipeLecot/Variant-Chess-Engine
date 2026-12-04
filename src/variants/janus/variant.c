#include "../fairy.h"

/*
 * Janus Chess (Werner Schoendorf, 1978). 10x8.
 * Two Januses (bishop + knight). Castling puts the king on b/i and the rook
 * on c/h.
 */

#define WK  SQV(4, 0)
#define BK  SQV(4, 7)

const VariantDef VARIANT = {
    .name = "janus",
    .description = "Janus Chess 10x8 with two archbishops",
    .startFen = "rjnbkqbnjr/pppppppppp/10/10/10/10/PPPPPPPPPP/RJNBKQBNJR w KQkq - 0 1",

    .pieces = {
        [PIECE_PAWN] = FB_PAWN("pawn"),
        [PIECE_KNIGHT] = FB_LEAP("knight", 'N', 320, FB_LEAP_KNIGHT),
        [PIECE_BISHOP] = FB_RIDE("bishop", 'B', 330, 0x00F0),
        [PIECE_ROOK] = FB_RIDE("rook", 'R', 500, 0x000F),
        [PIECE_QUEEN] = FB_RIDE("queen", 'Q', 900, 0x00FF),
        [PIECE_KING] = FB_KING('K'),
        [PIECE_ARCHBISHOP] = FB_RIDE_LEAP("janus", 'J', 800, 0x00F0, FB_LEAP_KNIGHT)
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
        .startRank = { 1, 6 }, .promotionRank = { 7, 0 },
        .promotionTypes = { PIECE_QUEEN, PIECE_ROOK, PIECE_BISHOP, PIECE_KNIGHT,
                            PIECE_ARCHBISHOP },
        .promotionTypeCount = 5
    },

    .castling = {
        .enabled = true, .style = CASTLE_STYLE_CLASSIC, .customTargets = true,
        .kingCount = { 1, 1 },
        .kingHome = { { WK, SQ_NONE }, { BK, SQ_NONE } },
        .rookHome = { { { SQV(9, 0), SQV(0, 0) }, { SQ_NONE, SQ_NONE } },
                      { { SQV(9, 7), SQV(0, 7) }, { SQ_NONE, SQ_NONE } } },
        .rightBit = { { { CASTLE_WK, CASTLE_WQ }, { 0, 0 } },
                      { { CASTLE_BK, CASTLE_BQ }, { 0, 0 } } },
        .kingTo = { { { SQV(8, 0), SQV(1, 0) }, { SQ_NONE, SQ_NONE } },
                    { { SQV(8, 7), SQV(1, 7) }, { SQ_NONE, SQ_NONE } } },
        .rookTo = { { { SQV(7, 0), SQV(2, 0) }, { SQ_NONE, SQ_NONE } },
                    { { SQV(7, 7), SQV(2, 7) }, { SQ_NONE, SQ_NONE } } }
    }
};
