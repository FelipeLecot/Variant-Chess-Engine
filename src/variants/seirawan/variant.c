#include "../fairy.h"

/*
 * Seirawan Chess (Yasser Seirawan and Bruce Harper, 2007). 8x8.
 *
 * Standard chess plus one Elephant (rook + knight) and one Hawk (bishop +
 * knight) held in hand. Moving a non-pawn off its original back-rank square
 * opens a gate: the mover may place one held piece on that square as part of
 * the same turn. Castling opens either vacated square, but only one.
 */

const VariantDef VARIANT = {
    .name = "seirawan",
    .description = "Seirawan Chess with elephant and hawk gating",
    .startFen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",

    .pieces = {
        [PIECE_PAWN] = FB_PAWN("pawn"),
        [PIECE_KNIGHT] = FB_LEAP("knight", 'N', 320, FB_LEAP_KNIGHT),
        [PIECE_BISHOP] = FB_RIDE("bishop", 'B', 330, 0x00F0),
        [PIECE_ROOK] = FB_RIDE("rook", 'R', 500, 0x000F),
        [PIECE_QUEEN] = FB_RIDE("queen", 'Q', 900, 0x00FF),
        [PIECE_KING] = FB_KING('K'),
        [PIECE_CHANCELLOR] = FB_RIDE_LEAP("elephant", 'E', 850, 0x000F, FB_LEAP_KNIGHT),
        [PIECE_ARCHBISHOP] = FB_RIDE_LEAP("hawk", 'H', 800, 0x00F0, FB_LEAP_KNIGHT)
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
                            PIECE_CHANCELLOR, PIECE_ARCHBISHOP },
        .promotionTypeCount = 6
    },

    .castling = {
        .enabled = true, .style = CASTLE_STYLE_CLASSIC,
        .kingCount = { 1, 1 },
        .kingHome = { { SQV(4, 0), SQ_NONE }, { SQV(4, 7), SQ_NONE } },
        .rookHome = { { { SQV(7, 0), SQV(0, 0) }, { SQ_NONE, SQ_NONE } },
                      { { SQV(7, 7), SQV(0, 7) }, { SQ_NONE, SQ_NONE } } },
        .rightBit = { { { CASTLE_WK, CASTLE_WQ }, { 0, 0 } },
                      { { CASTLE_BK, CASTLE_BQ }, { 0, 0 } } }
    },

    .rules = {
        .seirawan = true,
        .gateMask = { 0x00FF, 0x00FF }
    }
};
