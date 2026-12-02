#include "variants/common8.h"

const VariantDef VARIANT = {
    .name = "chancellor",
    .description = "Chancellor chess: queen replaced by chancellor",
    .startFen = "rnblkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBLKBNR w KQkq - 0 1",

    .pieces = {
        [PIECE_PAWN] = C8_PIECE_PAWN,
        [PIECE_KNIGHT] = C8_PIECE_KNIGHT,
        [PIECE_BISHOP] = C8_PIECE_BISHOP,
        [PIECE_ROOK] = C8_PIECE_ROOK,
        [PIECE_KING] = C8_PIECE_KING,
        [PIECE_CHANCELLOR] = C8_PIECE_CHANCELLOR,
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
