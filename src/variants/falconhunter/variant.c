#include "variants/common8.h"

const VariantDef VARIANT = {
    .name = "falconhunter",
    .description = "Falcon-Hunter chess: reserve pieces enter after a major is lost",
    .startFen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1 ;fh=1111;lm=0,0",

    .pieces = {
        [PIECE_PAWN] = C8_PIECE_PAWN,
        [PIECE_KNIGHT] = C8_PIECE_KNIGHT,
        [PIECE_BISHOP] = C8_PIECE_BISHOP,
        [PIECE_ROOK] = C8_PIECE_ROOK,
        [PIECE_QUEEN] = C8_PIECE_QUEEN,
        [PIECE_KING] = C8_PIECE_KING,
        [PIECE_FALCON] = C8_PIECE_FALCON,
        [PIECE_HUNTER] = C8_PIECE_HUNTER,
    },

    .directions = { 8, C8_DIRECTIONS },
    .leapGroupCount = C8_LEAP_COUNT,
    .leapGroups = C8_LEAP_GROUPS,
    .rayGroupCount = 1,
    .rayGroups = C8_RAY_GROUPS,

    .pawns = C8_PAWN_RULES,
    .castling = C8_CASTLING_CLASSIC,
    .rules = { .falconHunter = true, .defaultDepth = 4 }
};
