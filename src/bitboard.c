#include "bitboard.h"

Bitboard SQUARE_BB[NUM_SQUARES];

const Bitboard BB_EMPTY = {{0}};

Bitboard BB_ALL;

void initBitboards(void) {
    for (int sq = 0; sq < NUM_SQUARES; sq++) {
        SQUARE_BB[sq] = bbEmptyValue();
        bbSetBit(&SQUARE_BB[sq], sq);
    }

    BB_ALL = bbEmptyValue();
    for (int sq = 0; sq < NUM_SQUARES; sq++)
        bbSetBit(&BB_ALL, sq);
}
