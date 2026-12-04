#include "../fairy.h"

/*
 * Cheskers (Solomon Golomb, 1948). Played on the dark squares only.
 *
 * White: kings c1 e1, bishop a1, camel g1, pawns a3 b2 c3 d2 e3 f2 g3 h2.
 * Black: kings d8 f8, bishop h8, camel b8, pawns a7 b6 c7 d6 e7 f6 g7 h6.
 * Black moves first. Men and kings capture by jumping; captures are compulsory
 * and multi-jumps must be continued. A man promotes to king, bishop or camel.
 * A side loses when its last king is captured; stalemate also loses.
 */

const VariantDef VARIANT = {
    .name = "cheskers",
    .description = "Cheskers: chess and checkers on the dark squares",
    .startFen = "1m1k1k1b/p1p1p1p1/1p1p1p1p/8/8/P1P1P1P1/1P1P1P1P/B1K1K1M1 b - - 0 1",

    .pieces = {
        [PIECE_PAWN] = {
            .name = "man", .present = true, .letter = 'P', .value = 100,
            .movement = MOVEMENT_PAWN
        },
        [PIECE_KING] = {
            .name = "king", .present = true, .letter = 'K', .value = 500,
            .movement = MOVEMENT_KING, .leapGroup = FB_LEAP_KING
        },
        [PIECE_BISHOP] = FB_RIDE("bishop", 'B', 330, 0x00F0),
        [PIECE_CAMEL] = FB_LEAP("camel", 'M', 300, FB_LEAP_CAMEL)
    },

    .directions = { 8, FB_DIRECTIONS },
    .leapGroupCount = FB_LEAP_COUNT,
    .leapGroups = FB_LEAP_GROUPS,
    .rayGroupCount = 1,
    .rayGroups = FB_RAY_GROUPS,

    .pawns = {
        .doubleStep = false, .enPassant = false,
        .pushCount = { 0, 0 }, .captureCount = { 0, 0 },
        .startRank = { 1, 6 }, .promotionRank = { 7, 0 },
        .promotionTypes = { PIECE_KING, PIECE_BISHOP, PIECE_CAMEL },
        .promotionTypeCount = 3
    },

    .castling = { .enabled = false },

    .rules = {
        .captureKing = true,
        .cheskers = true,
        .winCondition = WIN_ALL_KINGS
    }
};
