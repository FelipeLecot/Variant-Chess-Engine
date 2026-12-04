#include "../fairy.h"

/*
 * Wolf Chess (Arno von Wilpert, 1943). 8x10.
 *
 * Wolf = rook + knight, fox = bishop + knight, nightrider, sergeant (a
 * non-promoting forward pawn), and an elephant promotion (queen +
 * nightrider).
 */

const VariantDef VARIANT = {
    .name = "wolf",
    .description = "Wolf Chess 8x10 with wolf, fox and nightrider",
    .startFen = "qwfrbbik/pssppssp/1pp2pp1/8/8/8/8/1PP2PP1/PSSPPSSP/KIBBRFWQ w - - 0 1",

    .pieces = {
        [PIECE_PAWN] = FB_PAWN("pawn"),
        [PIECE_KNIGHT] = FB_LEAP("knight", 'N', 320, FB_LEAP_KNIGHT),
        [PIECE_BISHOP] = FB_RIDE("bishop", 'B', 330, 0x00F0),
        [PIECE_ROOK] = FB_RIDE("rook", 'R', 500, 0x000F),
        [PIECE_QUEEN] = FB_RIDE("queen", 'Q', 900, 0x00FF),
        [PIECE_KING] = FB_KING('K'),
        [PIECE_CHANCELLOR] = FB_RIDE_LEAP("wolf", 'W', 850, 0x000F, FB_LEAP_KNIGHT),
        [PIECE_ARCHBISHOP] = FB_RIDE_LEAP("fox", 'F', 800, 0x00F0, FB_LEAP_KNIGHT),
        [PIECE_NIGHTRIDER] = {
            .name = "nightrider", .present = true, .letter = 'I', .value = 450,
            .movement = MOVEMENT_NIGHTRIDER, .leapGroup = FB_LEAP_KNIGHT
        },
        [PIECE_SERGEANT] = {
            .name = "sergeant", .present = true, .letter = 'S', .value = 120,
            .movement = MOVEMENT_SERGEANT_PAWN
        },
        [PIECE_ELEPHANT] = {
            .name = "elephant", .present = true, .letter = 'E', .value = 1100,
            .movement = MOVEMENT_RIDER, .rayMask = 0x00FF,
            .extraMoveCount = 1,
            .extraMoves = { { .movement = MOVEMENT_NIGHTRIDER,
                              .leapGroup = FB_LEAP_KNIGHT } }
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
        .startRank = { 1, 8 }, .promotionRank = { 9, 0 },
        .promotionTypes = { PIECE_QUEEN, PIECE_CHANCELLOR, PIECE_ARCHBISHOP,
                            PIECE_ROOK, PIECE_BISHOP, PIECE_NIGHTRIDER,
                            PIECE_ELEPHANT },
        .promotionTypeCount = 7
    },

    .sergeantPawns = {
        .doubleStep = true, .enPassant = false, .maxInitialStep = 2,
        .pushCount = { 1, 1 }, .pushDir = { { 0 }, { 1 } },
        .captureCount = { 2, 2 }, .captureDir = { { 4, 5 }, { 6, 7 } },
        .startRank = { 1, 8 }, .promotionRank = { -1, -1 },
        .promotionTypeCount = 0
    },

    .castling = { .enabled = false }
};
