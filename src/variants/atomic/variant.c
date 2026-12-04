#include "../fairy.h"

/* Atomic Chess. Every capture explodes: the capturing piece, the victim and
 * every adjacent non-pawn are removed. A king can never capture. The game is
 * won by exploding the enemy king; there is no checkmate. */

const VariantDef VARIANT = {
    .name = "atomic",
    .description = "Atomic Chess: every capture explodes",
    .startFen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",

    .pieces = {
        [PIECE_PAWN] = FB_PAWN("pawn"),
        [PIECE_KNIGHT] = FB_LEAP("knight", 'N', 320, FB_LEAP_KNIGHT),
        [PIECE_BISHOP] = FB_RIDE("bishop", 'B', 330, 0x00F0),
        [PIECE_ROOK] = FB_RIDE("rook", 'R', 500, 0x000F),
        [PIECE_QUEEN] = FB_RIDE("queen", 'Q', 900, 0x00FF),
        [PIECE_KING] = FB_KING('K')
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
        .startRank = { 1, 6 }, .promotionRank = { 7, 0 },
        .promotionTypes = { PIECE_QUEEN, PIECE_ROOK, PIECE_BISHOP, PIECE_KNIGHT },
        .promotionTypeCount = 4
    },

    .castling = {
        .enabled = true, .style = CASTLE_STYLE_CLASSIC,
        .kingCount = { 1, 1 },
        .kingHome = { { SQV(4, 0), SQ_NONE }, { SQV(4, 7), SQ_NONE } },
        .rookHome = { { { SQV(7, 0), SQV(0, 0) }, { SQ_NONE, SQ_NONE } },
                      { { SQV(7, 7), SQV(0, 7) }, { SQ_NONE, SQ_NONE } } },
        .rightBit = { { { CASTLE_WK, CASTLE_WQ }, { 0, 0 } },
                      { { CASTLE_BK, CASTLE_BQ }, { 0, 0 } } }
    },

    .rules = {
        .captureKing = true,
        .atomic = true,
        .winCondition = WIN_ATOMIC
    }
};
