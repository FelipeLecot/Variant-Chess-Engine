#include "zobrist.h"

static uint64_t PIECE_KEYS[2][PIECE_TYPE_COUNT][NUM_SQUARES];
static uint64_t SIDE_KEY;
static uint64_t CASTLING_KEYS[256];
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
    for (int i = 0; i < 256; i++) CASTLING_KEYS[i] = nextRandom();
    for (int sq = 0; sq < NUM_SQUARES; sq++) EP_KEYS[sq] = nextRandom();
}

uint64_t zobPieceKey(int color, int type, int sq) {
    return PIECE_KEYS[color][type][sq];
}

uint64_t zobSideKey(void) { return SIDE_KEY; }

uint64_t zobCastlingKey(int mask) { return CASTLING_KEYS[mask & 255]; }

uint64_t zobEpKey(int sq) { return EP_KEYS[sq]; }

static uint64_t mix(uint64_t value) {
    value ^= value >> 30;
    value *= 0xBF58476D1CE4E5B9ULL;
    value ^= value >> 27;
    value *= 0x94D049BB133111EBULL;
    value ^= value >> 31;
    return value;
}

uint64_t zobStateKey(const Board *board) {
    uint64_t key = 0x243F6A8885A308D3ULL;
    key ^= mix((uint64_t)(uint8_t)board->epVictimSquare + 0x100);
    for (int sq = 0; sq < NUM_SQUARES; sq++)
        if (bbTest(board->epTargets, sq)) key ^= mix((uint64_t)sq + 0x500);
    key ^= mix(((uint64_t)board->checkCount[WHITE] << 8)
               | board->checkCount[BLACK]);
    key ^= mix(((uint64_t)board->fairyInHand[WHITE][0] << 0)
               | ((uint64_t)board->fairyInHand[WHITE][1] << 1)
               | ((uint64_t)board->fairyInHand[BLACK][0] << 2)
               | ((uint64_t)board->fairyInHand[BLACK][1] << 3)
               | ((uint64_t)board->lostMajors[WHITE] << 8)
               | ((uint64_t)board->lostMajors[BLACK] << 16));
    if (board->duckSquare != SQ_NONE)
        key ^= mix((uint64_t)(uint8_t)board->duckSquare + 0x800);
    for (int color = 0; color < 2; color++) {
        for (int type = 0; type < PIECE_TYPE_COUNT; type++) {
            if (board->hand[color][type])
                key ^= mix((uint64_t)board->hand[color][type]
                           + 0x900 + (uint64_t)(color * PIECE_TYPE_COUNT + type) * 256);
            if (board->capturedPool[color][type])
                key ^= mix((uint64_t)board->capturedPool[color][type]
                           + 0xA00 + (uint64_t)(color * PIECE_TYPE_COUNT + type) * 256);
        }
        for (int slot = 0; slot < 2; slot++) {
            key ^= mix((uint64_t)board->seirawanInHand[color][slot] + 0xB00
                       + (uint64_t)(color * 2 + slot) * 8);
            key ^= mix((uint64_t)board->musketeerType[color][slot] + 0x600
                       + ((uint64_t)(color * 2 + slot) << 8));
            key ^= mix((uint64_t)(uint8_t)board->musketeerGate[color][slot] + 0x700
                       + ((uint64_t)(color * 2 + slot) << 8));
        }
        for (int king = 0; king < MAX_KINGS; king++) {
            key ^= mix((uint64_t)(uint8_t)board->castlingKingHome[color][king]
                       + 0x200 + ((uint64_t)(color * MAX_KINGS + king) << 8));
            for (int side = 0; side < 2; side++)
                key ^= mix((uint64_t)(uint8_t)board->castlingRookHome[color][king][side]
                           + 0x300 + ((uint64_t)((color * MAX_KINGS + king) * 2 + side) << 8));
        }
    }
    return key;
}
