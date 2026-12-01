#include "zobrist.h"

static uint64_t PIECE_KEYS[2][PIECE_TYPE_COUNT][NUM_SQUARES];
static uint64_t SIDE_KEY;
static uint64_t CASTLING_KEYS[16];
static uint64_t EP_KEYS[NUM_SQUARES];

static uint64_t rngState = 0x9E3779B97F4A7C15ULL;

static uint64_t nextRandom(void) {
    uint64_t x = rngState;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    rngState = x;
    return x;
}

void initZobrist(void) {
    for (int color = 0; color < 2; color++)
        for (int type = 0; type < PIECE_TYPE_COUNT; type++)
            for (int sq = 0; sq < NUM_SQUARES; sq++)
                PIECE_KEYS[color][type][sq] = nextRandom();

    SIDE_KEY = nextRandom();
    for (int i = 0; i < 16; i++) CASTLING_KEYS[i] = nextRandom();
    for (int sq = 0; sq < NUM_SQUARES; sq++) EP_KEYS[sq] = nextRandom();
}

uint64_t zobPieceKey(int color, int type, int sq) {
    return PIECE_KEYS[color][type][sq];
}

uint64_t zobSideKey(void) { return SIDE_KEY; }

uint64_t zobCastlingKey(int mask) { return CASTLING_KEYS[mask & 15]; }

uint64_t zobEpKey(int sq) { return EP_KEYS[sq]; }
