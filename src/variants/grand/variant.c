#include "../fairy.h"

/*
 * Grand Chess (Christian Freeling, 1984). 10x10.
 *
 * Rooks alone on the first rank, the army on the second, pawns on the third.
 * No castling. A pawn may promote on its 8th or 9th rank, or wait; it must
 * promote on the 10th. Promotion uses a previously captured piece of the same
 * colour (the engine keeps that pool in the position).
 */

const VariantDef VARIANT = {
    .name = "grand",
    .description = "Grand Chess 10x10 with marshal and cardinal",
    .startFen = "r8r/1nbqkmcbn1/pppppppppp/10/10/10/10/PPPPPPPPPP/1NBQKMCBN1/R8R w - - 0 1",

    .pieces = {
        [PIECE_PAWN] = FB_PAWN("pawn"),
        [PIECE_KNIGHT] = FB_LEAP("knight", 'N', 320, FB_LEAP_KNIGHT),
        [PIECE_BISHOP] = FB_RIDE("bishop", 'B', 330, 0x00F0),
        [PIECE_ROOK] = FB_RIDE("rook", 'R', 500, 0x000F),
        [PIECE_QUEEN] = FB_RIDE("queen", 'Q', 900, 0x00FF),
        [PIECE_KING] = FB_KING('K'),
        [PIECE_CHANCELLOR] = FB_RIDE_LEAP("marshal", 'M', 775, 0x000F, FB_LEAP_KNIGHT),
        [PIECE_ARCHBISHOP] = FB_RIDE_LEAP("cardinal", 'C', 825, 0x00F0, FB_LEAP_KNIGHT)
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
        .startRank = { 2, 7 },
        .promotionRank = { 9, 0 },
        .optionalPromotion = true,
        .optionalPromotionRank = { 7, 2 },
        .promotionTypes = { PIECE_QUEEN },
        .promotionTypeCount = 1
    },

    .castling = { .enabled = false },

    .rules = {
        .promotionPool = true
    }
};
