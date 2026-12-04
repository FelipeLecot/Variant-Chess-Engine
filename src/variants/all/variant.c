#include "variants/common8.h"

const VariantDef VARIANT = {
    .name = "all",
    .description = "All Pieces: every supported piece kind on one 8x8 board",
    .startFen = "rnbqkalz/pppppppp/fhgimjwx/2doce2/2DOCE2/FHGIMJWX/PPPPPPPP/RNBQKALZ w - - 0 1",

    .pieces = {
        [PIECE_PAWN] = C8_PIECE_PAWN,
        [PIECE_KNIGHT] = C8_PIECE_KNIGHT,
        [PIECE_BISHOP] = C8_PIECE_BISHOP,
        [PIECE_ROOK] = C8_PIECE_ROOK,
        [PIECE_QUEEN] = C8_PIECE_QUEEN,
        [PIECE_KING] = C8_PIECE_KING,
        [PIECE_CANNON] = C8_PIECE_CANNON,
        [PIECE_ELEPHANT] = C8_PIECE_ELEPHANT,
        [PIECE_BEROLINA] = C8_PIECE_BEROLINA,
        [PIECE_FALCON] = C8_PIECE_FALCON,
        [PIECE_HUNTER] = C8_PIECE_HUNTER,
        [PIECE_CHANCELLOR] = C8_PIECE_CHANCELLOR,
        [PIECE_ARCHBISHOP] = C8_PIECE_ARCHBISHOP,
        [PIECE_AMAZON] = C8_PIECE_AMAZON,
        [PIECE_GRASSHOPPER] = C8_PIECE_GRASSHOPPER,
        [PIECE_NIGHTRIDER] = C8_PIECE_NIGHTRIDER,
        [PIECE_CAMEL] = C8_PIECE_CAMEL,
        [PIECE_ZEBRA] = C8_PIECE_ZEBRA,
        [PIECE_WAZIR] = C8_PIECE_WAZIR,
        [PIECE_FERZ] = C8_PIECE_FERZ,
        [PIECE_COMMONER] = C8_PIECE_COMMONER,
        [PIECE_LEOPARD] = C8_PIECE_LEOPARD,
        [PIECE_UNICORN] = C8_PIECE_UNICORN,
        [PIECE_HAWK] = C8_PIECE_HAWK,
        [PIECE_FORTRESS] = C8_PIECE_FORTRESS,
        [PIECE_SPIDER] = C8_PIECE_SPIDER,
        /* Large-board pieces exist so the editor can parse them; this hidden
         * 8x8 build never places them. Duplicate letters are fine: the FEN
         * parser resolves to the first matching type. */
        [PIECE_BEAR] = { .name = "bear", .present = true, .letter = 'O',
                         .value = 450, .movement = MOVEMENT_LEAPER,
                         .leapGroup = C8_LEAP_KNIGHT },
        [PIECE_WILDEBEEST] = { .name = "wildebeest", .present = true, .letter = 'W',
                               .value = 600, .movement = MOVEMENT_LEAPER,
                               .leapGroup = C8_LEAP_KNIGHT },
        [PIECE_SERGEANT] = { .name = "sergeant", .present = true, .letter = 'S',
                             .value = 120, .movement = MOVEMENT_SERGEANT_PAWN },
        [PIECE_MISSILE] = { .name = "nuclea", .present = true, .letter = 'X',
                            .value = 400, .movement = MOVEMENT_KING,
                            .leapGroup = C8_LEAP_KING },
        [PIECE_MAHARAJAH] = { .name = "maharajah", .present = true, .letter = 'M',
                              .value = 20000, .movement = MOVEMENT_LEAPER,
                              .leapGroup = C8_LEAP_KING }
    },

    .directions = { 8, C8_DIRECTIONS },
    .leapGroupCount = C8_LEAP_COUNT,
    .leapGroups = C8_LEAP_GROUPS,
    .rayGroupCount = 1,
    .rayGroups = C8_RAY_GROUPS,

    .pawns = C8_PAWN_RULES,
    .berolinaPawns = C8_BEROLINA_RULES,
    .sergeantPawns = C8_PAWN_RULES,
    .castling = C8_CASTLING_NONE,
    .rules = { .defaultDepth = 3 }
};
