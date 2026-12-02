#include <ctype.h>
#include <stddef.h>

#include "variant.h"

/*
 * Los Alamos chess: 6x6 without bishops.
 *
 * One flat 6x6 board (36 cells). Rules match Los Alamos chess: pawns move one
 * square (no double-step), no en passant, no castling, and no promotion to a
 * bishop. Promotion keeps queen, rook, or knight.
 *
 * Starting array:
 *   rank 6: r n q k n r
 *   rank 5: p p p p p p
 *   ...
 *   rank 2: P P P P P P
 *   rank 1: R N Q K N R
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

/* One ray group holding every sliding direction. Pieces select a subset with
 * PieceSpec.rayMask; that keeps the geometry table single and shared. */
static const uint8_t RAY_DIRECTIONS[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };

static const LeapGroupDef LEAP_GROUPS[2] = {
    { 8, KNIGHT_DELTAS },
    { 8, KING_DELTAS   }
};

static const RayGroupDef RAY_GROUPS[1] = {
    { 8, RAY_DIRECTIONS }
};

const VariantDef VARIANT = {
    .name = "six",
    .description = "Los Alamos chess (6x6, no bishops, no double-step)",
    .startFen = "rnqknr/pppppp/6/6/PPPPPP/RNQKNR w - - 0 1",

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
            .name = "bishop", .present = false, .letter = 'B', .value = 330,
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
            .name = "cannon", .present = false, .letter = 'C', .value = 500,
            .movement = MOVEMENT_CANNON, .rayMask = 0x000F
        },
        [PIECE_ELEPHANT] = {
            .name = "elephant", .present = false, .letter = 'E', .value = 300,
            .movement = MOVEMENT_LEAPER, .leapGroup = 0
        }
    },

    .directions = { 8, DIRECTIONS },
    .leapGroupCount = 2,
    .leapGroups = LEAP_GROUPS,
    .rayGroupCount = 1,
    .rayGroups = RAY_GROUPS,

    .pawns = {
        .doubleStep = false,
        .enPassant = false,
        .noDoubleStepMask = 0,
        .pushCount = { 1, 1 },
        .pushDir = { { 0 }, { 1 } },    /* white N, black S */
        .captureCount = { 2, 2 },
        .captureDir = { { 4, 5 }, { 6, 7 } },
        .startRank = { 1, 4 },
        .promotionRank = { 5, 0 },
        .promotionTypes = { PIECE_QUEEN, PIECE_ROOK, PIECE_KNIGHT },
        .promotionTypeCount = 3
    },

    .castling = { .enabled = false }
};
