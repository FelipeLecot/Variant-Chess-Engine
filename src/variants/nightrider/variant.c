#include "variants/common8.h"

const VariantDef VARIANT = {
    .name = "nightrider",
    .description = "Nightrider chess: knights replaced by nightriders",
    .startFen = "ribqkbir/pppppppp/8/8/8/8/PPPPPPPP/RIBQKBIR w KQkq - 0 1",

    .pieces = {
        [PIECE_PAWN] = C8_PIECE_PAWN,
        [PIECE_NIGHTRIDER] = C8_PIECE_NIGHTRIDER,
        [PIECE_BISHOP] = C8_PIECE_BISHOP,
        [PIECE_ROOK] = C8_PIECE_ROOK,
        [PIECE_QUEEN] = C8_PIECE_QUEEN,
        [PIECE_KING] = C8_PIECE_KING,
    },

    .directions = { 8, C8_DIRECTIONS },
    .leapGroupCount = C8_LEAP_COUNT,
    .leapGroups = C8_LEAP_GROUPS,
    .rayGroupCount = 1,
    .rayGroups = C8_RAY_GROUPS,

    .pawns = C8_PAWN_RULES,
    .castling = C8_CASTLING_CLASSIC,
    .rules = { .defaultDepth = 4 }
};
