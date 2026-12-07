/*
 * Slider attack lookup: four methods on the board of the selected variant.
 *
 *   pattern   the v0.6 per-ray table: pack the blockers bit by bit, then index
 *   rayMagic  per-ray magic multiply into variable-size per-ray tables
 *   lineMagic per-square magic over all rook (or bishop) rays at once, the
 *             classic 8x8 scheme, generalized to BB_WORDS words
 *   bitscan   no table: find the first blocker with a bit scan and cut the ray
 *
 * Prints table memory, magic search time and ns per queen lookup. Every
 * method is checked against a direct ray walk before it is timed.
 *
 *   bin/raybench-<variant> [lookups=4000000] [density=0.35]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "engine.h"
#include "geometry.h"
#include "variant.h"

#define DIRS 8

static uint64_t rng = 0x1234567ULL;
static uint64_t next64(void) {
    rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
    return rng;
}
static uint64_t sparse64(void) { return next64() & next64() & next64(); }

static double nowSec(void) {
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec + ts.tv_nsec * 1e-9;
}

/* ---------- reference: walk the ray ---------- */

static Bitboard walk(int sq, int dir, Bitboard occ) {
    const Ray *ray = rayAt(0, sq, dir);
    Bitboard a = bbEmptyValue();
    for (int i = 0; i < ray->len; i++) {
        bbSetBit(&a, ray->squares[i]);
        if (bbTest(occ, ray->squares[i])) break;
    }
    return a;
}

/* ---------- multiword magic index ---------- */

typedef struct {
    Bitboard mask;
    uint64_t magic[BB_WORDS];
    uint8_t down[BB_WORDS]; /* lowest mask bit of each word, moved to bit 0 */
    int shift;
    uint32_t offset;
} Magic;

/* Each word is masked, moved down to bit 0 and multiplied by its own magic.
 * Without the move, a mask bit at position 63 could only reach bit 63 of
 * the product, and two such bits in different words would always collide. */
static inline uint32_t magicIndex(const Magic *m, Bitboard occ) {
    uint64_t h = 0;
    for (int w = 0; w < BB_WORDS; w++)
        h += ((occ.words[w] & m->mask.words[w]) >> m->down[w]) * m->magic[w];
    return (uint32_t)(h >> m->shift);
}

static void setDown(Magic *m) {
    for (int w = 0; w < BB_WORDS; w++)
        m->down[w] = m->mask.words[w] ? (uint8_t)__builtin_ctzll(m->mask.words[w]) : 0;
}

/* Occupancy with bit i of `pattern` placed on squares[i]. */
static Bitboard patternOcc(const int *squares, int bits, uint32_t pattern) {
    Bitboard occ = bbEmptyValue();
    for (int i = 0; i < bits; i++)
        if (pattern >> i & 1u) bbSetBit(&occ, squares[i]);
    return occ;
}

typedef Bitboard (*AttackFn)(int sq, int arg, Bitboard occ);

/* Finds a collision-free magic for one mask and fills `table` (2^(bits +
 * extra) entries). When `allowExtra` is set and the exact size does not
 * converge, the index gets one more bit. Returns candidates tried. */
static long findMagic(Magic *m, const int *squares, int bits, Bitboard *table,
                      AttackFn attackOf, int sq, int arg, bool allowExtra, int *extraOut) {
    uint32_t size = 1u << bits;
    Bitboard *occs = malloc(size * sizeof(Bitboard));
    Bitboard *atts = malloc(size * sizeof(Bitboard));
    uint32_t *stamp = calloc(2u * size, sizeof(uint32_t));
    for (uint32_t p = 0; p < size; p++) {
        occs[p] = patternOcc(squares, bits, p);
        atts[p] = attackOf(sq, arg, occs[p]);
    }
    int extra = 0;
    setDown(m);
    m->shift = 64 - (bits ? bits : 1);
    long tries = 0;
    for (uint32_t epoch = 1;; epoch++) {
        tries++;
        for (int w = 0; w < BB_WORDS; w++)
            m->magic[w] = m->mask.words[w] ? sparse64() : 0;
        bool ok = true;
        for (uint32_t p = 0; p < size && ok; p++) {
            uint32_t idx = magicIndex(m, occs[p]);
            if (stamp[idx] != epoch) {
                stamp[idx] = epoch;
                table[m->offset + idx] = atts[p];
            } else if (memcmp(&table[m->offset + idx], &atts[p], sizeof(Bitboard)) != 0) {
                ok = false;
            }
        }
        if (ok) break;
        if (allowExtra && extra == 0 && tries == 4000000) {
            extra = 1;
            m->shift -= 1;
        }
        if (tries == 40000000) {
            fprintf(stderr, "no magic: sq %d arg %d bits %d\n", sq, arg, bits);
            exit(2);
        }
    }
    if (extraOut) *extraOut = extra;
    free(occs); free(atts); free(stamp);
    return tries;
}

/* ---------- method: per-ray magic ---------- */

static Magic rayMagic[NUM_SQUARES][DIRS];
static Bitboard *rayMagicTable;

static Bitboard rayWalk(int sq, int dir, Bitboard occ) { return walk(sq, dir, occ); }

static long initRayMagic(size_t *bytes) {
    size_t total = 0;
    for (int sq = 0; sq < NUM_SQUARES; sq++)
        for (int d = 0; d < DIRS; d++) {
            const Ray *ray = rayAt(0, sq, d);
            int bits = ray->len > 1 ? ray->len - 1 : 0;
            rayMagic[sq][d].offset = (uint32_t)total;
            total += 1u << bits;
        }
    rayMagicTable = calloc(total, sizeof(Bitboard));
    *bytes = total * sizeof(Bitboard);
    long tries = 0;
    for (int sq = 0; sq < NUM_SQUARES; sq++)
        for (int d = 0; d < DIRS; d++) {
            const Ray *ray = rayAt(0, sq, d);
            int bits = ray->len > 1 ? ray->len - 1 : 0;
            int squares[MAX_RAY_LEN];
            Magic *m = &rayMagic[sq][d];
            m->mask = bbEmptyValue();
            for (int i = 0; i < bits; i++) {
                squares[i] = ray->squares[i];
                bbSetBit(&m->mask, squares[i]);
            }
            tries += findMagic(m, squares, bits, rayMagicTable, rayWalk, sq, d, false, NULL);
        }
    return tries;
}

static inline Bitboard queenRayMagic(int sq, Bitboard occ) {
    Bitboard a = bbEmptyValue();
    for (int d = 0; d < DIRS; d++) {
        const Magic *m = &rayMagic[sq][d];
        a = bbOr(a, rayMagicTable[m->offset + magicIndex(m, occ)]);
    }
    return a;
}

/* ---------- method: per-square line magic (rook set, bishop set) ---------- */

static Magic lineMagic[NUM_SQUARES][2];
static Bitboard *lineMagicTable;

static Bitboard lineWalk(int sq, int set, Bitboard occ) {
    Bitboard a = bbEmptyValue();
    for (int d = set * 4; d < set * 4 + 4; d++) a = bbOr(a, walk(sq, d, occ));
    return a;
}

static int lineSquares(int sq, int set, int *squares) {
    int bits = 0;
    for (int d = set * 4; d < set * 4 + 4; d++) {
        const Ray *ray = rayAt(0, sq, d);
        for (int i = 0; i + 1 < ray->len; i++) squares[bits++] = ray->squares[i];
    }
    return bits;
}

static int lineExtraBits;
static size_t lineMagicEntries(void) {
    size_t total = 0;
    int squares[4 * MAX_RAY_LEN];
    for (int sq = 0; sq < NUM_SQUARES; sq++)
        for (int set = 0; set < 2; set++) total += 1u << lineSquares(sq, set, squares);
    return total;
}

/* Tables are packed after the search, so a mask that needed an extra bit
 * pays for it and the others do not. Returns tries; *bytes is the packed size. */
static long initLineMagic(size_t *bytes) {
    int squares[4 * MAX_RAY_LEN];
    long tries = 0;
    size_t used = 0;
    Bitboard *scratch = NULL;
    size_t scratchSize = 0;
    Bitboard *packed = NULL;
    for (int sq = 0; sq < NUM_SQUARES; sq++)
        for (int set = 0; set < 2; set++) {
            int bits = lineSquares(sq, set, squares);
            size_t need = (size_t)2 << bits;
            if (need > scratchSize) {
                scratch = realloc(scratch, need * sizeof(Bitboard));
                scratchSize = need;
            }
            Magic *m = &lineMagic[sq][set];
            m->mask = bbEmptyValue();
            m->offset = 0;
            for (int i = 0; i < bits; i++) bbSetBit(&m->mask, squares[i]);
            int extra = 0;
            tries += findMagic(m, squares, bits, scratch, lineWalk, sq, set, true, &extra);
            lineExtraBits += extra;
            size_t entries = (size_t)1 << (bits + extra);
            packed = realloc(packed, (used + entries) * sizeof(Bitboard));
            memcpy(packed + used, scratch, entries * sizeof(Bitboard));
            m->offset = (uint32_t)used;
            used += entries;
        }
    free(scratch);
    lineMagicTable = packed;
    *bytes = used * sizeof(Bitboard);
    return tries;
}

static inline Bitboard queenLineMagic(int sq, Bitboard occ) {
    const Magic *r = &lineMagic[sq][0], *b = &lineMagic[sq][1];
    return bbOr(lineMagicTable[r->offset + magicIndex(r, occ)],
                lineMagicTable[b->offset + magicIndex(b, occ)]);
}

/* ---------- method: bit scan ---------- */

static Bitboard rayFull[NUM_SQUARES][DIRS];
static bool rayUp[DIRS];

static inline int bbMsb(Bitboard b) {
    for (int i = BB_WORDS - 1; i >= 0; i--)
        if (b.words[i]) return i * 64 + 63 - __builtin_clzll(b.words[i]);
    return -1;
}

static void initBitscan(void) {
    for (int d = 0; d < DIRS; d++) {
        const int8_t *delta = VARIANT.directions.deltas[VARIANT.rayGroups[0].directions[d]];
        rayUp[d] = delta[1] > 0 || (delta[1] == 0 && delta[0] > 0);
    }
    for (int sq = 0; sq < NUM_SQUARES; sq++)
        for (int d = 0; d < DIRS; d++) rayFull[sq][d] = walk(sq, d, bbEmptyValue());
}

static inline Bitboard queenBitscan(int sq, Bitboard occ) {
    Bitboard a = bbEmptyValue();
    for (int d = 0; d < DIRS; d++) {
        Bitboard ray = rayFull[sq][d];
        Bitboard blockers = bbAnd(ray, occ);
        if (!bbIsEmpty(blockers)) {
            int first = rayUp[d] ? bbLsb(blockers) : bbMsb(blockers);
            ray = bbAndNot(ray, rayFull[first][d]);
        }
        a = bbOr(a, ray);
    }
    return a;
}

/* ---------- method: v0.6 pattern table ---------- */

/* The v0.6 layout: a fixed 2^min(L-1, 10) slot per (square, direction), the
 * blocker pattern packed one bit test at a time, longer rays walked. */
#define PATTERN_BITS ((MAX_RAY_LEN - 2) > 10 ? 10 : ((MAX_RAY_LEN > 2) ? (MAX_RAY_LEN - 2) : 1))
#define PATTERN_SLOTS (1u << PATTERN_BITS)
#define PATTERN_DIR_SLOTS 16 /* v0.6 MAX_DIRECTIONS */

static Bitboard *patternTable;

static void initPattern(void) {
    patternTable = calloc((size_t)NUM_SQUARES * PATTERN_DIR_SLOTS * PATTERN_SLOTS,
                          sizeof(Bitboard));
    for (int sq = 0; sq < NUM_SQUARES; sq++)
        for (int d = 0; d < DIRS; d++) {
            const Ray *ray = rayAt(0, sq, d);
            int bits = ray->len > 0 ? ray->len - 1 : 0;
            if (bits > PATTERN_BITS) continue;
            Bitboard *slot = &patternTable[((size_t)sq * PATTERN_DIR_SLOTS + d) * PATTERN_SLOTS];
            for (uint32_t p = 0; p < (1u << bits); p++) {
                Bitboard a = bbEmptyValue();
                for (int i = 0; i < ray->len; i++) {
                    bbSetBit(&a, ray->squares[i]);
                    if (i < ray->len - 1 && (p >> i & 1u)) break;
                }
                slot[p] = a;
            }
        }
}

static inline Bitboard patternRay(int sq, int d, Bitboard occ) {
    const Ray *ray = rayAt(0, sq, d);
    if (ray->len == 0) return bbEmptyValue();
    if (ray->len - 1 > PATTERN_BITS) return walk(sq, d, occ);
    uint32_t p = 0;
    for (int i = 0; i < ray->len - 1; i++)
        if (bbTest(occ, ray->squares[i])) p |= 1u << i;
    return patternTable[((size_t)sq * PATTERN_DIR_SLOTS + d) * PATTERN_SLOTS + p];
}

static inline Bitboard queenPattern(int sq, Bitboard occ) {
    Bitboard a = bbEmptyValue();
    for (int d = 0; d < DIRS; d++) a = bbOr(a, patternRay(sq, d, occ));
    return a;
}

/* ---------- driver ---------- */

typedef Bitboard (*QueenFn)(int sq, Bitboard occ);

static double timeMethod(QueenFn fn, const int *sqs, const Bitboard *occs, int n, int reps,
                         uint64_t *sink) {
    double t0 = nowSec();
    uint64_t s = 0;
    for (int r = 0; r < reps; r++)
        for (int i = 0; i < n; i++) s += (uint64_t)bbPopcount(fn(sqs[i], occs[i]));
    *sink += s;
    return (nowSec() - t0) * 1e9 / ((double)n * reps);
}

int main(int argc, char **argv) {
    long lookups = argc > 1 ? atol(argv[1]) : 4000000;
    double density = argc > 2 ? atof(argv[2]) : 0.35;
    engineInit();

    const int n = 1 << 14;
    int *sqs = malloc(n * sizeof(int));
    Bitboard *occs = malloc(n * sizeof(Bitboard));
    for (int i = 0; i < n; i++) {
        sqs[i] = (int)(next64() % NUM_SQUARES);
        occs[i] = bbEmptyValue();
        for (int s = 0; s < NUM_SQUARES; s++)
            if ((double)(next64() >> 11) / (double)(1ULL << 53) < density) bbSetBit(&occs[i], s);
    }
    int reps = (int)(lookups / n);
    if (reps < 1) reps = 1;

    size_t rayBytes = 0;
    double t0 = nowSec();
    long rayTries = initRayMagic(&rayBytes);
    double rayInit = nowSec() - t0;

    size_t lineBytes = lineMagicEntries() * sizeof(Bitboard);
    bool lineFeasible = lineBytes <= (size_t)64 << 20;
    double lineInit = 0;
    long lineTries = 0;
    if (lineFeasible) {
        t0 = nowSec();
        lineTries = initLineMagic(&lineBytes);
        lineInit = nowSec() - t0;
    }
    initBitscan();
    initPattern();

    /* Check every method against the walk before timing it. */
    for (int i = 0; i < n; i++) {
        Bitboard want = bbEmptyValue();
        for (int d = 0; d < DIRS; d++) want = bbOr(want, walk(sqs[i], d, occs[i]));
        Bitboard got[4] = {
            queenPattern(sqs[i], occs[i]), queenRayMagic(sqs[i], occs[i]),
            lineFeasible ? queenLineMagic(sqs[i], occs[i]) : want,
            queenBitscan(sqs[i], occs[i])
        };
        for (int k = 0; k < 4; k++)
            if (memcmp(&got[k], &want, sizeof(want)) != 0) {
                printf("method %d wrong at sq %d\n", k, sqs[i]);
                return 1;
            }
    }

    uint64_t sink = 0;
    double nsPattern = timeMethod(queenPattern, sqs, occs, n, reps, &sink);
    double nsRay = timeMethod(queenRayMagic, sqs, occs, n, reps, &sink);
    double nsLine = lineFeasible ? timeMethod(queenLineMagic, sqs, occs, n, reps, &sink) : 0;
    double nsScan = timeMethod(queenBitscan, sqs, occs, n, reps, &sink);

    size_t patternBytes = (size_t)NUM_SQUARES * PATTERN_DIR_SLOTS * PATTERN_SLOTS * sizeof(Bitboard);
    printf("board %dx%d words %d density %.2f sink %llu\n", BOARD_FILES, BOARD_RANKS, BB_WORDS,
           density, (unsigned long long)(sink & 1));
    printf("method     table_bytes  init_ms  magic_tries  ns_per_queen\n");
    printf("pattern    %11zu  %7s  %11s  %12.2f\n", patternBytes, "-", "-", nsPattern);
    printf("rayMagic   %11zu  %7.1f  %11ld  %12.2f\n", rayBytes, rayInit * 1e3, rayTries, nsRay);
    if (lineFeasible)
        printf("lineMagic  %11zu  %7.1f  %11ld  %12.2f  (%d masks +1 bit)\n", lineBytes,
               lineInit * 1e3, lineTries, nsLine, lineExtraBits);
    else
        printf("lineMagic  %11zu  %7s  %11s  %12s\n", lineBytes, "skip", "-", "too big");
    printf("bitscan    %11zu  %7s  %11s  %12.2f\n",
           (size_t)NUM_SQUARES * DIRS * sizeof(Bitboard), "-", "-", nsScan);
    return 0;
}
