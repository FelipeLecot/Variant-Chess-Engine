#include "../fairy.h"

/*
 * Bear Chess (Mikhail Sosnovsky, 1985). 10x10.
 *
 * Back rank RNBBeQKBeBNR. The Bear leaps to the whole second perimeter:
 * dabbaba + alfil + knight. Pawns may advance up to three squares on their
 * first move, with en passant on every crossed square, and may promote to a
 * Bear. Castling puts the king on c/h.
 */

const VariantDef VARIANT = {
    .name = "bear",
    .description = "Bear Chess 10x10 with a second-perimeter leaper",
    .startFen = "rnbzqkzbnr/pppppppppp/10/10/10/10/10/10/PPPPPPPPPP/RNBZQKZBNR w KQkq - 0 1",

    .pieces = {
        [PIECE_PAWN] = FB_PAWN("pawn"),
        [PIECE_KNIGHT] = FB_LEAP("knight", 'N', 320, FB_LEAP_KNIGHT),
        [PIECE_BISHOP] = FB_RIDE("bishop", 'B', 330, 0x00F0),
        [PIECE_ROOK] = FB_RIDE("rook", 'R', 500, 0x000F),
        [PIECE_QUEEN] = FB_RIDE("queen", 'Q', 900, 0x00FF),
        [PIECE_KING] = FB_KING('K'),
        [PIECE_BEAR] = FB_LEAP("bear", 'Z', 760, FB_LEAP_BEAR)
    },

    .directions = { 8, FB_DIRECTIONS },
    .leapGroupCount = FB_LEAP_COUNT,
    .leapGroups = FB_LEAP_GROUPS,
    .rayGroupCount = 1,
    .rayGroups = FB_RAY_GROUPS,

    .pawns = {
        .doubleStep = true, .enPassant = true, .maxInitialStep = 3,
        .pushCount = { 1, 1 }, .pushDir = { { 0 }, { 1 } },
        .captureCount = { 2, 2 }, .captureDir = { { 4, 5 }, { 6, 7 } },
        .startRank = { 1, 8 }, .promotionRank = { 9, 0 },
        .promotionTypes = { PIECE_QUEEN, PIECE_ROOK, PIECE_BISHOP, PIECE_KNIGHT,
                            PIECE_BEAR },
        .promotionTypeCount = 5
    },

    .castling = {
        .enabled = true, .style = CASTLE_STYLE_CLASSIC, .customTargets = true,
        .kingCount = { 1, 1 },
        .kingHome = { { SQV(5, 0), SQ_NONE }, { SQV(5, 9), SQ_NONE } },
        .rookHome = { { { SQV(9, 0), SQV(0, 0) }, { SQ_NONE, SQ_NONE } },
                      { { SQV(9, 9), SQV(0, 9) }, { SQ_NONE, SQ_NONE } } },
        .rightBit = { { { CASTLE_WK, CASTLE_WQ }, { 0, 0 } },
                      { { CASTLE_BK, CASTLE_BQ }, { 0, 0 } } },
        .kingTo = { { { SQV(7, 0), SQV(2, 0) }, { SQ_NONE, SQ_NONE } },
                    { { SQV(7, 9), SQV(2, 9) }, { SQ_NONE, SQ_NONE } } },
        .rookTo = { { { SQV(6, 0), SQV(3, 0) }, { SQ_NONE, SQ_NONE } },
                    { { SQV(6, 9), SQV(3, 9) }, { SQ_NONE, SQ_NONE } } }
    }
};
