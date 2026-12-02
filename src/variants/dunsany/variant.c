#include "variants/common8.h"

const VariantDef VARIANT = {
    .name = "dunsany",
    .description = "Dunsany chess: 32 white pawns, black moves first",
    .startFen = "rnbqkbnr/pppppppp/8/8/PPPPPPPP/PPPPPPPP/PPPPPPPP/PPPPPPPP b kq - 0 1",

    .pieces = {
        [PIECE_PAWN] = C8_PIECE_PAWN,
        [PIECE_KNIGHT] = C8_PIECE_KNIGHT,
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

    .pawns = C8_DUNSANY_PAWN_RULES,
    .castling = C8_CASTLING_CLASSIC,
    .rules = { .kingless = { true, false }, .winCondition = WIN_ELIMINATION, .eliminationWinner = BLACK, .defaultDepth = 4 }
};
