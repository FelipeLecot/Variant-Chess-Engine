#ifndef BITBOARD_H
#define BITBOARD_H

#include <stdbool.h>
#include <stdint.h>

#include "config.h"

/*
 * Generic bitboard: an array of BB_WORDS 64-bit words.
 *
 * The hex engine proved the useful trick for this project: the board shape does
 * not need to be 8x8. Here the width is derived from NUM_SQUARES, so the same
 * code covers 36 cells (6x6), 100 cells (10x10), or any future board up to the
 * compiled word count.
 */
typedef struct {
    uint64_t words[BB_WORDS];
} Bitboard;

extern Bitboard SQUARE_BB[NUM_SQUARES];

/* Bits above NUM_SQUARES inside the last word are always kept at zero. */
extern const Bitboard BB_EMPTY;
extern Bitboard BB_ALL;

void initBitboards(void);

static inline Bitboard bbEmptyValue(void) {
    Bitboard b = {{0}};
    return b;
}

static inline bool bbIsEmpty(Bitboard b) {
    for (int i = 0; i < BB_WORDS; i++)
        if (b.words[i]) return false;
    return true;
}

static inline bool bbTest(Bitboard b, int sq) {
    return (b.words[sq >> 6] >> (sq & 63)) & 1ULL;
}

static inline void bbSetBit(Bitboard *b, int sq) {
    b->words[sq >> 6] |= 1ULL << (sq & 63);
}

static inline void bbClearBit(Bitboard *b, int sq) {
    b->words[sq >> 6] &= ~(1ULL << (sq & 63));
}

static inline Bitboard bbAnd(Bitboard a, Bitboard b) {
    Bitboard r;
    for (int i = 0; i < BB_WORDS; i++) r.words[i] = a.words[i] & b.words[i];
    return r;
}

static inline Bitboard bbOr(Bitboard a, Bitboard b) {
    Bitboard r;
    for (int i = 0; i < BB_WORDS; i++) r.words[i] = a.words[i] | b.words[i];
    return r;
}

static inline Bitboard bbXor(Bitboard a, Bitboard b) {
    Bitboard r;
    for (int i = 0; i < BB_WORDS; i++) r.words[i] = a.words[i] ^ b.words[i];
    return r;
}

static inline Bitboard bbAndNot(Bitboard a, Bitboard b) {
    Bitboard r;
    for (int i = 0; i < BB_WORDS; i++) r.words[i] = a.words[i] & ~b.words[i];
    return r;
}

static inline Bitboard bbNot(Bitboard a) {
    Bitboard r;
    for (int i = 0; i < BB_WORDS; i++) r.words[i] = ~a.words[i];
    /* Mask the unused tail of the last word. */
    if (NUM_SQUARES & 63)
        r.words[BB_WORDS - 1] &= (1ULL << (NUM_SQUARES & 63)) - 1ULL;
    return r;
}

static inline int bbPopcount(Bitboard b) {
    int n = 0;
    for (int i = 0; i < BB_WORDS; i++)
        n += __builtin_popcountll(b.words[i]);
    return n;
}

/* Least-significant set bit. Caller must guarantee the bitboard is non-empty. */
static inline int bbLsb(Bitboard b) {
    for (int i = 0; i < BB_WORDS; i++)
        if (b.words[i]) return i * 64 + __builtin_ctzll(b.words[i]);
    return -1;
}

#endif
