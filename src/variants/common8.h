#ifndef VARIANT_COMMON8_H
#define VARIANT_COMMON8_H

/*
 * Shared tables for 8x8 variants.
 *
 * This header is included by one variant translation unit at a time, so every
 * `static const` table has one copy in the final binary. It only removes
 * duplication of the standard 8x8 geometry; each variant still owns its
 * VariantDef in its own file.
 */

#include "variant.h"

#define SQ8(file, rank) ((int8_t)((rank) * 8 + (file)))

static const int8_t C8_DIRECTIONS[8][2] = {
    { 0,  1}, /* 0 N  */
    { 0, -1}, /* 1 S  */
    { 1,  0}, /* 2 E  */
    {-1,  0}, /* 3 W  */
    { 1,  1}, /* 4 NE */
    {-1,  1}, /* 5 NW */
    { 1, -1}, /* 6 SE */
    {-1, -1}  /* 7 SW */
};

static const int8_t C8_KNIGHT_DELTAS[8][2] = {
    { 1,  2}, { 2,  1}, { 2, -1}, { 1, -2},
    {-1, -2}, {-2, -1}, {-2,  1}, {-1,  2}
};

static const int8_t C8_KING_DELTAS[8][2] = {
    { 0,  1}, { 1,  1}, { 1,  0}, { 1, -1},
    { 0, -1}, {-1, -1}, {-1,  0}, {-1,  1}
};

static const int8_t C8_CAMEL_DELTAS[8][2] = {
    { 1,  3}, { 3,  1}, { 3, -1}, { 1, -3},
    {-1, -3}, {-3, -1}, {-3,  1}, {-1,  3}
};

static const int8_t C8_ZEBRA_DELTAS[8][2] = {
    { 2,  3}, { 3,  2}, { 3, -2}, { 2, -3},
    {-2, -3}, {-3, -2}, {-3,  2}, {-2,  3}
};

static const int8_t C8_WAZIR_DELTAS[4][2] = {
    { 0,  1}, { 1,  0}, { 0, -1}, {-1,  0}
};

static const int8_t C8_FERZ_DELTAS[4][2] = {
    { 1,  1}, { 1, -1}, {-1, -1}, {-1,  1}
};

static const int8_t C8_ELEPHANT_DELTAS[8][2] = {
    { 1,  1}, {-1,  1}, { 1, -1}, {-1, -1},
    { 2,  2}, {-2,  2}, { 2, -2}, {-2, -2}
};

/* Musketeer Chess leap groups. */
static const int8_t C8_ORTHO2_DELTAS[4][2] = {
    { 2,  0}, {-2,  0}, { 0,  2}, { 0, -2}
};
static const int8_t C8_WIDE_KNIGHT_DELTAS[4][2] = {
    { 2,  1}, { 2, -1}, {-2,  1}, {-2, -1}
};
static const int8_t C8_EXTENDED_KNIGHT_DELTAS[8][2] = {
    { 1,  3}, { 3,  1}, { 3, -1}, { 1, -3},
    {-1, -3}, {-3, -1}, {-3,  1}, {-1,  3}
};
static const int8_t C8_TWO_THREE_DELTAS[16][2] = {
    { 0,  2}, { 0,  3}, { 2,  0}, { 3,  0},
    { 2,  2}, { 3,  3}, { 2, -2}, { 3, -3},
    { 0, -2}, { 0, -3}, {-2,  0}, {-3,  0},
    {-2, -2}, {-3, -3}, {-2,  2}, {-3,  3}
};
static const int8_t C8_FORTRESS_KNIGHT_DELTAS[4][2] = {
    { 1,  2}, {-1,  2}, { 1, -2}, {-1, -2}
};
static const int8_t C8_ELEPHANT2_DELTAS[8][2] = {
    { 2,  0}, {-2,  0}, { 0,  2}, { 0, -2},
    { 2,  2}, { 2, -2}, {-2,  2}, {-2, -2}
};

/* Leap group indices. */
enum {
    C8_LEAP_KNIGHT = 0,
    C8_LEAP_KING,
    C8_LEAP_CAMEL,
    C8_LEAP_ZEBRA,
    C8_LEAP_WAZIR,
    C8_LEAP_FERZ,
    C8_LEAP_ELEPHANT,
    C8_LEAP_ORTHO2,
    C8_LEAP_WIDE_KNIGHT,
    C8_LEAP_EXTENDED_KNIGHT,
    C8_LEAP_TWO_THREE,
    C8_LEAP_FORTRESS_KNIGHT,
    C8_LEAP_ELEPHANT2,
    C8_LEAP_COUNT
};

static const LeapGroupDef C8_LEAP_GROUPS[C8_LEAP_COUNT] = {
    { 8, C8_KNIGHT_DELTAS },
    { 8, C8_KING_DELTAS },
    { 8, C8_CAMEL_DELTAS },
    { 8, C8_ZEBRA_DELTAS },
    { 4, C8_WAZIR_DELTAS },
    { 4, C8_FERZ_DELTAS },
    { 8, C8_ELEPHANT_DELTAS },
    { 4, C8_ORTHO2_DELTAS },
    { 4, C8_WIDE_KNIGHT_DELTAS },
    { 8, C8_EXTENDED_KNIGHT_DELTAS },
    { 16, C8_TWO_THREE_DELTAS },
    { 4, C8_FORTRESS_KNIGHT_DELTAS },
    { 8, C8_ELEPHANT2_DELTAS }
};

static const uint8_t C8_RAY_DIRECTIONS[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };

static const RayGroupDef C8_RAY_GROUPS[1] = {
    { 8, C8_RAY_DIRECTIONS }
};

#define C8_PAWN_RULES { \
    .doubleStep = true, .enPassant = true, .noDoubleStepMask = 0, \
    .maxInitialStep = 2, \
    .pushCount = { 1, 1 }, .pushDir = { { 0 }, { 1 } }, \
    .captureCount = { 2, 2 }, .captureDir = { { 4, 5 }, { 6, 7 } }, \
    .startRank = { 1, 6 }, .promotionRank = { 7, 0 }, \
    .promotionTypes = { PIECE_QUEEN, PIECE_ROOK, PIECE_BISHOP, PIECE_KNIGHT }, \
    .promotionTypeCount = 4 \
}

#define C8_BEROLINA_RULES { \
    .doubleStep = true, .enPassant = true, .noDoubleStepMask = 0, \
    .maxInitialStep = 2, \
    .pushCount = { 2, 2 }, .pushDir = { { 4, 5 }, { 6, 7 } }, \
    .captureCount = { 1, 1 }, .captureDir = { { 0 }, { 1 } }, \
    .startRank = { 1, 6 }, .promotionRank = { 7, 0 }, \
    .promotionTypes = { PIECE_QUEEN, PIECE_ROOK, PIECE_BISHOP, PIECE_KNIGHT }, \
    .promotionTypeCount = 4 \
}

#define C8_CASTLING_CLASSIC { \
    .enabled = true, .style = CASTLE_STYLE_CLASSIC, \
    .kingCount = { 1, 1 }, \
    .kingHome = { { SQ8(4, 0), SQ_NONE }, { SQ8(4, 7), SQ_NONE } }, \
    .rookHome = { \
        { { SQ8(7, 0), SQ8(0, 0) }, { SQ_NONE, SQ_NONE } }, \
        { { SQ8(7, 7), SQ8(0, 7) }, { SQ_NONE, SQ_NONE } } \
    }, \
    .rightBit = { \
        { { CASTLE_WK, CASTLE_WQ }, { 0, 0 } }, \
        { { CASTLE_BK, CASTLE_BQ }, { 0, 0 } } \
    } \
}

#define C8_CASTLING_CHESS960 { \
    .enabled = true, .style = CASTLE_STYLE_CHESS960, \
    .kingCount = { 1, 1 }, \
    .kingHome = { { SQ_NONE, SQ_NONE }, { SQ_NONE, SQ_NONE } }, \
    .rookHome = { \
        { { SQ_NONE, SQ_NONE }, { SQ_NONE, SQ_NONE } }, \
        { { SQ_NONE, SQ_NONE }, { SQ_NONE, SQ_NONE } } \
    }, \
    .rightBit = { \
        { { CASTLE_WK, CASTLE_WQ }, { 0, 0 } }, \
        { { CASTLE_BK, CASTLE_BQ }, { 0, 0 } } \
    } \
}

#define C8_CASTLING_NONE { .enabled = false }

#define C8_PIECE_PAWN { \
    .name = "pawn", .present = true, .letter = 'P', .value = 100, \
    .movement = MOVEMENT_PAWN \
}
#define C8_PIECE_KNIGHT { \
    .name = "knight", .present = true, .letter = 'N', .value = 320, \
    .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_KNIGHT \
}
#define C8_PIECE_BISHOP { \
    .name = "bishop", .present = true, .letter = 'B', .value = 330, \
    .movement = MOVEMENT_RIDER, .rayGroup = 0, .rayMask = 0x00F0 \
}
#define C8_PIECE_ROOK { \
    .name = "rook", .present = true, .letter = 'R', .value = 500, \
    .movement = MOVEMENT_RIDER, .rayGroup = 0, .rayMask = 0x000F \
}
#define C8_PIECE_QUEEN { \
    .name = "queen", .present = true, .letter = 'Q', .value = 900, \
    .movement = MOVEMENT_RIDER, .rayGroup = 0, .rayMask = 0x00FF \
}
#define C8_PIECE_KING { \
    .name = "king", .present = true, .letter = 'K', .value = 20000, \
    .movement = MOVEMENT_KING, .leapGroup = C8_LEAP_KING \
}
#define C8_PIECE_CANNON { \
    .name = "cannon", .present = true, .letter = 'C', .value = 500, \
    .movement = MOVEMENT_CANNON, .rayGroup = 0, .rayMask = 0x000F \
}
#define C8_PIECE_ELEPHANT { \
    .name = "elephant", .present = true, .letter = 'E', .value = 300, \
    .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_ELEPHANT \
}
/* Musketeer Chess pieces. */
#define C8_PIECE_MUSKETEER_CANNON { \
    .name = "cannon", .present = true, .letter = 'C', .value = 500, \
    .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_KING, \
    .extraMoveCount = 2, \
    .extraMoves = { \
        { .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_ORTHO2 }, \
        { .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_WIDE_KNIGHT } \
    } \
}
#define C8_PIECE_MUSKETEER_ELEPHANT { \
    .name = "elephant", .present = true, .letter = 'E', .value = 600, \
    .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_KING, \
    .extraMoveCount = 1, \
    .extraMoves = { { .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_ELEPHANT2 } } \
}
#define C8_PIECE_LEOPARD { \
    .name = "leopard", .present = true, .letter = 'S', .value = 550, \
    .movement = MOVEMENT_RIDER, .rayGroup = 0, .rayMask = 0x00F0, .maxRange = 2, \
    .extraMoveCount = 1, \
    .extraMoves = { { .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_KNIGHT } } \
}
#define C8_PIECE_UNICORN { \
    .name = "unicorn", .present = true, .letter = 'U', .value = 600, \
    .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_KNIGHT, \
    .extraMoveCount = 1, \
    .extraMoves = { { .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_EXTENDED_KNIGHT } } \
}
#define C8_PIECE_HAWK { \
    .name = "hawk", .present = true, .letter = 'V', .value = 550, \
    .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_TWO_THREE \
}
#define C8_PIECE_FORTRESS { \
    .name = "fortress", .present = true, .letter = 'Y', .value = 700, \
    .movement = MOVEMENT_RIDER, .rayGroup = 0, .rayMask = 0x00F0, .maxRange = 3, \
    .extraMoveCount = 2, \
    .extraMoves = { \
        { .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_FORTRESS_KNIGHT }, \
        { .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_ORTHO2 } \
    } \
}
#define C8_PIECE_SPIDER { \
    .name = "spider", .present = true, .letter = 'T', .value = 650, \
    .movement = MOVEMENT_RIDER, .rayGroup = 0, .rayMask = 0x00F0, .maxRange = 2, \
    .extraMoveCount = 2, \
    .extraMoves = { \
        { .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_KNIGHT }, \
        { .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_ORTHO2 } \
    } \
}
#define C8_PIECE_BEROLINA { \
    .name = "berolina", .present = true, .letter = 'D', .value = 100, \
    .movement = MOVEMENT_BEROLINA_PAWN \
}
#define C8_PIECE_FALCON { \
    .name = "falcon", .present = true, .letter = 'F', .value = 400, \
    .movement = MOVEMENT_DIRECTIONAL_RIDER, .rayGroup = 0, \
    .forwardMask = { 0x0030, 0x00C0 }, .backwardMask = { 0x0002, 0x0001 } \
}
#define C8_PIECE_HUNTER { \
    .name = "hunter", .present = true, .letter = 'H', .value = 400, \
    .movement = MOVEMENT_DIRECTIONAL_RIDER, .rayGroup = 0, \
    .forwardMask = { 0x0001, 0x0002 }, .backwardMask = { 0x00C0, 0x0030 } \
}
#define C8_PIECE_CHANCELLOR { \
    .name = "chancellor", .present = true, .letter = 'L', .value = 850, \
    .movement = MOVEMENT_RIDER, .rayGroup = 0, .rayMask = 0x000F, \
    .extraMoveCount = 1, \
    .extraMoves = { { .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_KNIGHT } } \
}
#define C8_PIECE_ARCHBISHOP { \
    .name = "archbishop", .present = true, .letter = 'A', .value = 800, \
    .movement = MOVEMENT_RIDER, .rayGroup = 0, .rayMask = 0x00F0, \
    .extraMoveCount = 1, \
    .extraMoves = { { .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_KNIGHT } } \
}
#define C8_PIECE_AMAZON { \
    .name = "amazon", .present = true, .letter = 'Z', .value = 1100, \
    .movement = MOVEMENT_RIDER, .rayGroup = 0, .rayMask = 0x00FF, \
    .extraMoveCount = 1, \
    .extraMoves = { { .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_KNIGHT } } \
}
#define C8_PIECE_GRASSHOPPER { \
    .name = "grasshopper", .present = true, .letter = 'G', .value = 350, \
    .movement = MOVEMENT_GRASSHOPPER, .rayGroup = 0, .rayMask = 0x00FF \
}
#define C8_PIECE_NIGHTRIDER { \
    .name = "nightrider", .present = true, .letter = 'I', .value = 450, \
    .movement = MOVEMENT_NIGHTRIDER, .leapGroup = C8_LEAP_KNIGHT \
}
#define C8_PIECE_CAMEL { \
    .name = "camel", .present = true, .letter = 'M', .value = 300, \
    .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_CAMEL \
}
#define C8_PIECE_ZEBRA { \
    .name = "zebra", .present = true, .letter = 'J', .value = 300, \
    .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_ZEBRA \
}
#define C8_PIECE_WAZIR { \
    .name = "wazir", .present = true, .letter = 'W', .value = 150, \
    .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_WAZIR \
}
#define C8_PIECE_FERZ { \
    .name = "ferz", .present = true, .letter = 'X', .value = 150, \
    .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_FERZ \
}
#define C8_PIECE_COMMONER { \
    .name = "commoner", .present = true, .letter = 'O', .value = 300, \
    .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_KING \
}

#endif
