#include "variants/common8.h"

/*
 * Hayward Double Chess (1916): 16x12, two complete armies per side.
 *
 * Each side has two royal kings. Checkmate either one and the game ends.
 * Pawns may advance one to four squares from their starting rank, and a pawn
 * that crosses several squares can be taken en passant on any of them.
 * A king may castle only with the rooks on its own half of the board.
 */

#define SQ16(file, rank) ((int16_t)((rank) * 16 + (file)))

const VariantDef VARIANT = {
    .name = "doublechess",
    .description = "Hayward Double Chess: 16x12, two armies and two kings per side",
    .startFen = "rnbqkbnrrnbqkbnr/pppppppppppppppp/16/16/16/16/16/16/16/16/PPPPPPPPPPPPPPPP/RNBQKBNRRNBQKBNR w HAPIhapi - 0 1",

    .pieces = {
        [PIECE_PAWN] = C8_PIECE_PAWN,
        [PIECE_KNIGHT] = C8_PIECE_KNIGHT,
        [PIECE_BISHOP] = C8_PIECE_BISHOP,
        [PIECE_ROOK] = C8_PIECE_ROOK,
        [PIECE_QUEEN] = C8_PIECE_QUEEN,
        [PIECE_KING] = C8_PIECE_KING,
    },

    .directions = { 8, C8_DIRECTIONS },
    .leapGroupCount = C8_LEAP_COUNT,
    .leapGroups = C8_LEAP_GROUPS,
    .rayGroupCount = 1,
    .rayGroups = C8_RAY_GROUPS,

    .pawns = {
        .doubleStep = true,
        .enPassant = true,
        .noDoubleStepMask = 0,
        .maxInitialStep = 4,
        .pushCount = { 1, 1 },
        .pushDir = { { 0 }, { 1 } },
        .captureCount = { 2, 2 },
        .captureDir = { { 4, 5 }, { 6, 7 } },
        .startRank = { 1, 10 },
        .promotionRank = { 11, 0 },
        .promotionTypes = { PIECE_QUEEN, PIECE_ROOK, PIECE_BISHOP, PIECE_KNIGHT },
        .promotionTypeCount = 4
    },
    .castling = {
        .enabled = true,
        .style = CASTLE_STYLE_CLASSIC,
        .kingCount = { 2, 2 },
        .kingHome = {
            { SQ16(4, 0), SQ16(12, 0) },   /* white e1, m1 */
            { SQ16(4, 11), SQ16(12, 11) }  /* black e12, m12 */
        },
        .rookHome = {
            {
                { SQ16(7, 0), SQ16(0, 0) },   /* white e-side: h1, a1 */
                { SQ16(15, 0), SQ16(8, 0) }   /* white m-side: p1, i1 */
            },
            {
                { SQ16(7, 11), SQ16(0, 11) }, /* black e-side: h12, a12 */
                { SQ16(15, 11), SQ16(8, 11) } /* black m-side: p12, i12 */
            }
        },
        .rightBit = {
            { { CASTLE_WK, CASTLE_WQ }, { 16, 32 } },
            { { CASTLE_BK, CASTLE_BQ }, { 64, 128 } }
        }
    },
    .rules = { .defaultDepth = 3 }
};
