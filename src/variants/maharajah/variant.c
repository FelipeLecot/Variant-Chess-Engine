#include "../fairy.h"

/*
 * Maharajah and the Sepoys. 8x8.
 *
 * White has one royal Maharajah on e1 that moves as queen + knight. Black has
 * the full orthodox army. Black wins by checkmating the Maharajah, White by
 * checkmating the black king. Black pawns never promote.
 */

const VariantDef VARIANT = {
    .name = "maharajah",
    .description = "Maharajah and the Sepoys: one amazon against a full army",
    .startFen = "rnbqkbnr/pppppppp/8/8/8/8/8/4M3 w - - 0 1",

    .pieces = {
        [PIECE_PAWN] = FB_PAWN("pawn"),
        [PIECE_KNIGHT] = FB_LEAP("knight", 'N', 320, FB_LEAP_KNIGHT),
        [PIECE_BISHOP] = FB_RIDE("bishop", 'B', 330, 0x00F0),
        [PIECE_ROOK] = FB_RIDE("rook", 'R', 500, 0x000F),
        [PIECE_QUEEN] = FB_RIDE("queen", 'Q', 900, 0x00FF),
        [PIECE_KING] = FB_KING('K'),
        [PIECE_MAHARAJAH] = {
            .name = "maharajah", .present = true, .royal = true,
            .letter = 'M', .value = 20000,
            .movement = MOVEMENT_RIDER, .rayMask = 0x00FF,
            .extraMoveCount = 1,
            .extraMoves = { { .movement = MOVEMENT_LEAPER,
                              .leapGroup = FB_LEAP_KNIGHT } }
        }
    },

    .directions = { 8, FB_DIRECTIONS },
    .leapGroupCount = FB_LEAP_COUNT,
    .leapGroups = FB_LEAP_GROUPS,
    .rayGroupCount = 1,
    .rayGroups = FB_RAY_GROUPS,

    .pawns = {
        .doubleStep = true, .enPassant = true, .maxInitialStep = 2,
        .pushCount = { 1, 1 }, .pushDir = { { 0 }, { 1 } },
        .captureCount = { 2, 2 }, .captureDir = { { 4, 5 }, { 6, 7 } },
        .startRank = { 1, 6 }, .promotionRank = { -1, -1 },
        .promotionTypeCount = 0
    },

    .castling = {
        .enabled = true, .style = CASTLE_STYLE_CLASSIC,
        .kingCount = { 0, 1 },
        .kingHome = { { SQ_NONE, SQ_NONE }, { SQV(4, 7), SQ_NONE } },
        .rookHome = { { { SQ_NONE, SQ_NONE }, { SQ_NONE, SQ_NONE } },
                      { { SQV(7, 7), SQV(0, 7) }, { SQ_NONE, SQ_NONE } } },
        .rightBit = { { { 0, 0 }, { 0, 0 } },
                      { { CASTLE_BK, CASTLE_BQ }, { 0, 0 } } }
    }
};
