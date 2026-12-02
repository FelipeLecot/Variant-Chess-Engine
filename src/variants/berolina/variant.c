#include "variants/common8.h"

const VariantDef VARIANT = {
    .name = "berolina",
    .description = "Berolina chess: diagonal pawn pushes, straight captures",
    .startFen = "rnbqkbnr/dddddddd/8/8/8/8/DDDDDDDD/RNBQKBNR w KQkq - 0 1",

    .pieces = {
        [PIECE_KNIGHT] = C8_PIECE_KNIGHT,
        [PIECE_BISHOP] = C8_PIECE_BISHOP,
        [PIECE_ROOK] = C8_PIECE_ROOK,
        [PIECE_QUEEN] = C8_PIECE_QUEEN,
        [PIECE_BEROLINA] = C8_PIECE_BEROLINA,
        [PIECE_KING] = C8_PIECE_KING,
    },

    .directions = { 8, C8_DIRECTIONS },
    .leapGroupCount = C8_LEAP_COUNT,
    .leapGroups = C8_LEAP_GROUPS,
    .rayGroupCount = 1,
    .rayGroups = C8_RAY_GROUPS,

    .pawns = {0},
    .berolinaPawns = C8_BEROLINA_RULES,
    .castling = C8_CASTLING_CLASSIC,
    .rules = { .defaultDepth = 4 }
};
