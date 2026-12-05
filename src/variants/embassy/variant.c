#include "../fairy.h"

/*
 * Embassy Chess, Kevin Hill (2005). 10x8.
 *
 * Grand Chess' opening array on a 10x8 board, otherwise Capablanca rules:
 * chancellor (R+N) and archbishop (B+N), pawns may double-step, and castling
 * moves the king three squares toward the rook.
 *
 * Start rank RNBQKCABNR: king e1/e8, rooks a1/j1 and a8/j8. Castling sends the
 * king to h1/b1 (h8/b8) and the rook to g1/c1 (g8/c8).
 */

#define WK  SQV(4, 0)
#define WKR SQV(9, 0)
#define WQR SQV(0, 0)
#define BK  SQV(4, 7)
#define BKR SQV(9, 7)
#define BQR SQV(0, 7)

const VariantDef VARIANT = {
    .name = "embassy",
    .description = "Embassy Chess 10x8 with chancellor and archbishop",
    .startFen = "rnbqkcabnr/pppppppppp/10/10/10/10/PPPPPPPPPP/RNBQKCABNR w KQkq - 0 1",

    .pieces = {
        [PIECE_PAWN] = FB_PAWN("pawn"),
        [PIECE_KNIGHT] = FB_LEAP("knight", 'N', 320, FB_LEAP_KNIGHT),
        [PIECE_BISHOP] = FB_RIDE("bishop", 'B', 330, 0x00F0),
        [PIECE_ROOK] = FB_RIDE("rook", 'R', 500, 0x000F),
        [PIECE_QUEEN] = FB_RIDE("queen", 'Q', 900, 0x00FF),
        [PIECE_KING] = FB_KING('K'),
        [PIECE_CHANCELLOR] = FB_RIDE_LEAP("chancellor", 'C', 850, 0x000F, FB_LEAP_KNIGHT),
        [PIECE_ARCHBISHOP] = FB_RIDE_LEAP("archbishop", 'A', 800, 0x00F0, FB_LEAP_KNIGHT)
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
                            PIECE_CHANCELLOR, PIECE_ARCHBISHOP },
        .promotionTypeCount = 6
    },

    .castling = {
        .enabled = true, .style = CASTLE_STYLE_CLASSIC, .customTargets = true,
        .kingCount = { 1, 1 },
        .kingHome = { { WK, SQ_NONE }, { BK, SQ_NONE } },
        .rookHome = { { { WKR, WQR }, { SQ_NONE, SQ_NONE } },
                      { { BKR, BQR }, { SQ_NONE, SQ_NONE } } },
        .rightBit = { { { CASTLE_WK, CASTLE_WQ }, { 0, 0 } },
                      { { CASTLE_BK, CASTLE_BQ }, { 0, 0 } } },
        .kingTo = { { { SQV(7, 0), SQV(1, 0) }, { SQ_NONE, SQ_NONE } },
                    { { SQV(7, 7), SQV(1, 7) }, { SQ_NONE, SQ_NONE } } },
        .rookTo = { { { SQV(6, 0), SQV(2, 0) }, { SQ_NONE, SQ_NONE } },
                    { { SQV(6, 7), SQV(2, 7) }, { SQ_NONE, SQ_NONE } } }
    }
};
