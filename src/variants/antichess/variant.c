#include "../fairy.h"

/* Antichess / Losing Chess. Captures are compulsory. The king is an ordinary
 * capturable piece, promotion may choose a king, and a player wins by losing
 * every piece or by being stalemated. */

const VariantDef VARIANT = {
    .name = "antichess",
    .description = "Antichess: lose every piece to win",
    .startFen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w - - 0 1",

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
        .promotionTypes = { PIECE_QUEEN, PIECE_ROOK, PIECE_BISHOP, PIECE_KNIGHT,
                            PIECE_KING },
        .promotionTypeCount = 5
    },

    .castling = { .enabled = false },

    .rules = {
        .captureKing = true,
        .forcedCapture = true,
        .winCondition = WIN_ANTICHESS
    }
};
