#include "variants/common8.h"

/*
 * Musketeer Chess 1.0 by Zied Haddad.
 *
 * The 8x8 play area is standard chess. Each side also selects two of ten
 * musketeer pieces and stores them behind its back rank on a virtual row. A
 * stored piece enters automatically when the piece in front of it first moves;
 * if that gate helper is captured first, the stored piece is lost.
 *
 * The setup phase is handled by the platform. The engine receives the finished
 * placement in the `;m=` FEN extension and only owns play.
 */

const VariantDef VARIANT = {
    .name = "musketeer",
    .description = "Musketeer Chess: two chosen fairy pieces gate from the back rank",
    .startFen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1 ;m=Cb,Sd,cg,sf",

    .pieces = {
        [PIECE_PAWN] = C8_PIECE_PAWN,
        [PIECE_KNIGHT] = C8_PIECE_KNIGHT,
        [PIECE_BISHOP] = C8_PIECE_BISHOP,
        [PIECE_ROOK] = C8_PIECE_ROOK,
        [PIECE_QUEEN] = C8_PIECE_QUEEN,
        [PIECE_KING] = C8_PIECE_KING,
        [PIECE_CANNON] = C8_PIECE_MUSKETEER_CANNON,
        [PIECE_ELEPHANT] = C8_PIECE_MUSKETEER_ELEPHANT,
        [PIECE_CHANCELLOR] = C8_PIECE_CHANCELLOR,
        [PIECE_ARCHBISHOP] = C8_PIECE_ARCHBISHOP,
        [PIECE_AMAZON] = C8_PIECE_AMAZON,
        [PIECE_LEOPARD] = C8_PIECE_LEOPARD,
        [PIECE_UNICORN] = C8_PIECE_UNICORN,
        [PIECE_HAWK] = C8_PIECE_HAWK,
        [PIECE_FORTRESS] = C8_PIECE_FORTRESS,
        [PIECE_SPIDER] = C8_PIECE_SPIDER,
    },

    .directions = { 8, C8_DIRECTIONS },
    .leapGroupCount = C8_LEAP_COUNT,
    .leapGroups = C8_LEAP_GROUPS,
    .rayGroupCount = 1,
    .rayGroups = C8_RAY_GROUPS,

    .pawns = C8_PAWN_RULES,
    .castling = C8_CASTLING_CLASSIC,
    .rules = { .musketeer = true, .defaultDepth = 3 }
};
