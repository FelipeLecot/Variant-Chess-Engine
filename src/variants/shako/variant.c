#include <stddef.h>

#include "variant.h"

/*
 * Shako, Jean-Louis Cazaux (1997), 10x10.
 *
 * Starting array (files a..j, ranks 1..10):
 *   rank 10: C . . . . . . . . c
 *   rank  9: E . . . . . . . . e
 *   rank  8: p p p p p p p p p p
 *   ranks 7..4: empty
 *   rank  3: P P P P P P P P P P
 *   rank  2: E R N B Q K B N R E
 *   rank  1: C . . . . . . . . C
 *
 * New pieces:
 *   Cannon   - moves like a rook; captures by jumping exactly one screen.
 *   Elephant - fers + alfil: steps one or two squares diagonally, jumping.
 *
 * Castling: king f2, rooks b2 and i2. King moves two squares toward the chosen
 * rook; the rook lands on the square the king crossed.
 */

#define SQ(file, rank) ((int8_t)((rank) * BOARD_FILES + (file)))

static const int8_t DIRECTIONS[8][2] = {
    { 0,  1}, /* 0 N  */
    { 0, -1}, /* 1 S  */
    { 1,  0}, /* 2 E  */
    {-1,  0}, /* 3 W  */
    { 1,  1}, /* 4 NE */
    {-1,  1}, /* 5 NW */
    { 1, -1}, /* 6 SE */
    {-1, -1}  /* 7 SW */
};

static const int8_t KNIGHT_DELTAS[8][2] = {
    { 1,  2}, { 2,  1}, { 2, -1}, { 1, -2},
    {-1, -2}, {-2, -1}, {-2,  1}, {-1,  2}
};

static const int8_t KING_DELTAS[8][2] = {
    { 0,  1}, { 1,  1}, { 1,  0}, { 1, -1},
    { 0, -1}, {-1, -1}, {-1,  0}, {-1,  1}
};

/* Fers (one diagonal) plus alfil (two diagonals): 8 jump targets. */
static const int8_t ELEPHANT_DELTAS[8][2] = {
    { 1,  1}, {-1,  1}, { 1, -1}, {-1, -1},
    { 2,  2}, {-2,  2}, { 2, -2}, {-2, -2}
};

static const uint8_t RAY_DIRECTIONS[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };

static const LeapGroupDef LEAP_GROUPS[3] = {
    { 8, KNIGHT_DELTAS   },
    { 8, KING_DELTAS     },
    { 8, ELEPHANT_DELTAS }
};

static const RayGroupDef RAY_GROUPS[1] = {
    { 8, RAY_DIRECTIONS }
};

const VariantDef VARIANT = {
    .name = "shako",
    .description = "Shako 10x10 with cannons and elephants",
    .startFen = "c8c/ernbqknbre/pppppppppp/10/10/10/10/PPPPPPPPPP/ERNBQKBNRE/C8C w KQkq - 0 1",

    .pieces = {
        [PIECE_PAWN] = {
            .name = "pawn", .present = true, .letter = 'P', .value = 100,
            .movement = MOVEMENT_PAWN
        },
        [PIECE_KNIGHT] = {
            .name = "knight", .present = true, .letter = 'N', .value = 320,
            .movement = MOVEMENT_LEAPER, .leapGroup = 0
        },
        [PIECE_BISHOP] = {
            .name = "bishop", .present = true, .letter = 'B', .value = 330,
            .movement = MOVEMENT_RIDER, .rayMask = 0x00F0
        },
        [PIECE_ROOK] = {
            .name = "rook", .present = true, .letter = 'R', .value = 500,
            .movement = MOVEMENT_RIDER, .rayMask = 0x000F
        },
        [PIECE_QUEEN] = {
            .name = "queen", .present = true, .letter = 'Q', .value = 900,
            .movement = MOVEMENT_RIDER, .rayMask = 0x00FF
        },
        [PIECE_KING] = {
            .name = "king", .present = true, .letter = 'K', .value = 20000,
            .movement = MOVEMENT_KING, .leapGroup = 1
        },
        [PIECE_CANNON] = {
            .name = "cannon", .present = true, .letter = 'C', .value = 465,
            .movement = MOVEMENT_CANNON, .rayMask = 0x000F
        },
        [PIECE_ELEPHANT] = {
            .name = "elephant", .present = true, .letter = 'E', .value = 350,
            .movement = MOVEMENT_LEAPER, .leapGroup = 2
        }
    },

    .directions = { 8, DIRECTIONS },
    .leapGroupCount = 3,
    .leapGroups = LEAP_GROUPS,
    .rayGroupCount = 1,
    .rayGroups = RAY_GROUPS,

    .pawns = {
        .doubleStep = true,
        .enPassant = true,
        .noDoubleStepMask = 0,
        .pushCount = { 1, 1 },
        .pushDir = { { 0 }, { 1 } },    /* white N, black S */
        .captureCount = { 2, 2 },
        .captureDir = { { 4, 5 }, { 6, 7 } },
        .startRank = { 2, 7 },
        .promotionRank = { 9, 0 },
        .promotionTypes = {
            PIECE_QUEEN, PIECE_ROOK, PIECE_CANNON,
            PIECE_BISHOP, PIECE_KNIGHT, PIECE_ELEPHANT
        },
        .promotionTypeCount = 6
    },

    .castling = {
        .enabled = true,
        .kingCount = { 1, 1 },
        .kingHome = { { SQ(5, 1), SQ_NONE }, { SQ(5, 8), SQ_NONE } },
        .rookHome = {
            { { SQ(8, 1), SQ(1, 1) }, { SQ_NONE, SQ_NONE } },  /* i2 / b2 */
            { { SQ(8, 8), SQ(1, 8) }, { SQ_NONE, SQ_NONE } }   /* i9 / b9 */
        },
        .rightBit = {
            { { CASTLE_WK, CASTLE_WQ }, { 0, 0 } },
            { { CASTLE_BK, CASTLE_BQ }, { 0, 0 } }
        }
    }
};
