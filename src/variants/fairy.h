#ifndef VARIANT_FAIRY_H
#define VARIANT_FAIRY_H

/* Shared geometry and piece macros for the rectangular fairy variants. The
 * deltas are board-size independent; only SQV() changes with BOARD_FILES. */

#include "variant.h"

#define SQV(file, rank) ((int8_t)((rank) * BOARD_FILES + (file)))

static const int8_t FB_DIRECTIONS[8][2] = {
    { 0,  1}, { 0, -1}, { 1,  0}, {-1,  0},
    { 1,  1}, {-1,  1}, { 1, -1}, {-1, -1}
};
static const int8_t FB_KNIGHT[8][2] = {
    { 1,  2}, { 2,  1}, { 2, -1}, { 1, -2},
    {-1, -2}, {-2, -1}, {-2,  1}, {-1,  2}
};
static const int8_t FB_KING[8][2] = {
    { 0,  1}, { 1,  1}, { 1,  0}, { 1, -1},
    { 0, -1}, {-1, -1}, {-1,  0}, {-1,  1}
};
static const int8_t FB_CAMEL[8][2] = {
    { 1,  3}, { 3,  1}, { 3, -1}, { 1, -3},
    {-1, -3}, {-3, -1}, {-3,  1}, {-1,  3}
};
static const int8_t FB_ELEPHANT[8][2] = {
    { 1,  1}, {-1,  1}, { 1, -1}, {-1, -1},
    { 2,  2}, {-2,  2}, { 2, -2}, {-2, -2}
};
static const int8_t FB_BEAR[16][2] = {
    { 0,  2}, { 2,  0}, { 0, -2}, {-2,  0},
    { 2,  2}, { 2, -2}, {-2,  2}, {-2, -2},
    { 1,  2}, { 2,  1}, { 2, -1}, { 1, -2},
    {-1, -2}, {-2, -1}, {-2,  1}, {-1,  2}
};
static const int8_t FB_WILDEBEEST[16][2] = {
    { 1,  2}, { 2,  1}, { 2, -1}, { 1, -2},
    {-1, -2}, {-2, -1}, {-2,  1}, {-1,  2},
    { 1,  3}, { 3,  1}, { 3, -1}, { 1, -3},
    {-1, -3}, {-3, -1}, {-3,  1}, {-1,  3}
};
static const int8_t FB_ZEBRA[8][2] = {
    { 2,  3}, { 3,  2}, { 3, -2}, { 2, -3},
    {-2, -3}, {-3, -2}, {-3,  2}, {-2,  3}
};

enum {
    FB_LEAP_KNIGHT = 0,
    FB_LEAP_KING,
    FB_LEAP_CAMEL,
    FB_LEAP_ELEPHANT,
    FB_LEAP_BEAR,
    FB_LEAP_WILDEBEEST,
    FB_LEAP_ZEBRA,
    FB_LEAP_COUNT
};

static const LeapGroupDef FB_LEAP_GROUPS[FB_LEAP_COUNT] = {
    { 8,  FB_KNIGHT },
    { 8,  FB_KING },
    { 8,  FB_CAMEL },
    { 8,  FB_ELEPHANT },
    { 16, FB_BEAR },
    { 16, FB_WILDEBEEST },
    { 8,  FB_ZEBRA }
};

static const uint8_t FB_RAY_DIRECTIONS[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
static const RayGroupDef FB_RAY_GROUPS[1] = { { 8, FB_RAY_DIRECTIONS } };

#define FB_PAWN(nm) { \
    .name = nm, .present = true, .letter = 'P', .value = 100, \
    .movement = MOVEMENT_PAWN \
}
#define FB_LEAP(nm, lt, val, grp) { \
    .name = nm, .present = true, .letter = lt, .value = val, \
    .movement = MOVEMENT_LEAPER, .leapGroup = grp \
}
#define FB_RIDE(nm, lt, val, mk) { \
    .name = nm, .present = true, .letter = lt, .value = val, \
    .movement = MOVEMENT_RIDER, .rayMask = mk \
}
#define FB_RIDE_LEAP(nm, lt, val, mk, grp) { \
    .name = nm, .present = true, .letter = lt, .value = val, \
    .movement = MOVEMENT_RIDER, .rayMask = mk, \
    .extraMoveCount = 1, \
    .extraMoves = { { .movement = MOVEMENT_LEAPER, .leapGroup = grp } } \
}
#define FB_KING(lt) { \
    .name = "king", .present = true, .letter = lt, .value = 20000, \
    .movement = MOVEMENT_KING, .leapGroup = FB_LEAP_KING \
}

#endif
