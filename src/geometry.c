#include <stdlib.h>
#include <string.h>

#include "geometry.h"

/*
 * All tables are sized from the compile-time variant so the memory cost tracks
 * the board, not a worst case:
 *
 *   6x6   : longest ray 5, 16 blocker patterns per ray
 *   10x10 : longest ray 9, 256 blocker patterns per ray
 *
 * Tables are heap-allocated per ray/leap group so adding a group never pays for
 * groups the variant does not use.
 */

static Ray *rays;              /* [rayGroup][sq][MAX_DIRECTIONS] */
static Bitboard *riderTables;  /* [rayGroup][sq][MAX_DIRECTIONS][MAX_RAY_PATTERNS] */
static Bitboard *leapTables;   /* [leapGroup][sq] */

int squareFile(int sq) { return sq % BOARD_FILES; }
int squareRank(int sq) { return sq / BOARD_FILES; }

int fileRankSquare(int file, int rank) {
    if (file < 0 || file >= BOARD_FILES || rank < 0 || rank >= BOARD_RANKS)
        return SQ_NONE;
    return rank * BOARD_FILES + file;
}

int stepSquare(int sq, int fileDelta, int rankDelta) {
    int file = squareFile(sq) + fileDelta;
    int rank = squareRank(sq) + rankDelta;
    return fileRankSquare(file, rank);
}

int stepDirection(int sq, int direction) {
    if (direction < 0 || direction >= VARIANT.directions.count) return SQ_NONE;
    const int8_t *d = VARIANT.directions.deltas[direction];
    return stepSquare(sq, d[0], d[1]);
}

int rayGroupDirCount(int rayGroup) {
    if (rayGroup < 0 || rayGroup >= VARIANT.rayGroupCount) return 0;
    return VARIANT.rayGroups[rayGroup].count;
}

int rayGroupCount(void) { return VARIANT.rayGroupCount; }

void freeGeometry(void) {
    free(rays);
    free(riderTables);
    free(leapTables);
    rays = NULL;
    riderTables = NULL;
    leapTables = NULL;
}

const Ray *rayAt(int rayGroup, int sq, int dir) {
    int dirs = rayGroupDirCount(rayGroup);
    if (dir < 0 || dir >= dirs) return NULL;
    return &rays[(rayGroup * NUM_SQUARES + sq) * MAX_DIRECTIONS + dir];
}

static Bitboard *leapSlot(int leapGroup, int sq) {
    return &leapTables[leapGroup * NUM_SQUARES + sq];
}

static Bitboard *riderSlot(int rayGroup, int sq, int dir) {
    return &riderTables[((rayGroup * NUM_SQUARES + sq) * MAX_DIRECTIONS + dir)
                        * MAX_RAY_PATTERNS];
}

static void buildRay(Ray *ray, int sq, int fileDelta, int rankDelta) {
    ray->len = 0;
    int next = stepSquare(sq, fileDelta, rankDelta);
    while (next != SQ_NONE && ray->len < MAX_RAY_LEN) {
        ray->squares[ray->len++] = (int16_t)next;
        next = stepSquare(next, fileDelta, rankDelta);
    }
}

/* Pack the occupancy of ray squares 0..len-2. The endpoint is excluded because
 * it is always attacked whether or not it is occupied. */
static uint32_t rayPattern(Bitboard occupancy, const Ray *ray) {
    uint32_t pattern = 0;
    int bits = ray->len > 0 ? ray->len - 1 : 0;
    if (bits > MAX_RAY_PATTERN_BITS) bits = MAX_RAY_PATTERN_BITS;
    for (int i = 0; i < bits; i++)
        if (bbTest(occupancy, ray->squares[i])) pattern |= 1u << i;
    return pattern;
}

/* Walk a ray directly. Used for rays too long for the precomputed table
 * (Double Chess has 15-square rays; a 2^14 table per direction is too big). */
static Bitboard scanRay(const Ray *ray, Bitboard occupancy) {
    Bitboard attack = bbEmptyValue();
    for (int i = 0; i < ray->len; i++) {
        bbSetBit(&attack, ray->squares[i]);
        if (bbTest(occupancy, ray->squares[i])) break;
    }
    return attack;
}

/* Fill one ray's attack table. A ray of length L needs 2^(L-1) entries, but
 * rays longer than the table cap are scanned instead and need no table. */
static void fillRayTable(Bitboard *table, const Ray *ray) {
    int bits = ray->len > 0 ? ray->len - 1 : 0;
    if (bits > MAX_RAY_PATTERN_BITS) return;
    uint32_t patterns = 1u << bits;
    for (uint32_t pattern = 0; pattern < patterns; pattern++) {
        Bitboard attack = bbEmptyValue();
        for (int i = 0; i < ray->len; i++) {
            bbSetBit(&attack, ray->squares[i]);
            if (i < ray->len - 1 && ((pattern >> i) & 1u)) break;
        }
        table[pattern] = attack;
    }
}

void initGeometry(void) {
    freeGeometry();

    /* Rays. */
    size_t rayCount = (size_t)VARIANT.rayGroupCount * NUM_SQUARES * MAX_DIRECTIONS;
    rays = calloc(rayCount, sizeof(Ray));
    riderTables = calloc(rayCount * MAX_RAY_PATTERNS, sizeof(Bitboard));

    for (int g = 0; g < VARIANT.rayGroupCount; g++) {
        const RayGroupDef *group = &VARIANT.rayGroups[g];
        for (int sq = 0; sq < NUM_SQUARES; sq++) {
            for (int d = 0; d < group->count; d++) {
                int direction = group->directions[d];
                const int8_t *delta = VARIANT.directions.deltas[direction];
                Ray *ray = &rays[(g * NUM_SQUARES + sq) * MAX_DIRECTIONS + d];
                buildRay(ray, sq, delta[0], delta[1]);
                fillRayTable(riderSlot(g, sq, d), ray);
            }
        }
    }

    /* Leaps. */
    size_t leapCount = (size_t)VARIANT.leapGroupCount * NUM_SQUARES;
    leapTables = calloc(leapCount, sizeof(Bitboard));
    for (int g = 0; g < VARIANT.leapGroupCount; g++) {
        const LeapGroupDef *group = &VARIANT.leapGroups[g];
        for (int sq = 0; sq < NUM_SQUARES; sq++) {
            Bitboard *targets = leapSlot(g, sq);
            for (int i = 0; i < group->count; i++) {
                int to = stepSquare(sq, group->deltas[i][0], group->deltas[i][1]);
                if (to != SQ_NONE) bbSetBit(targets, to);
            }
        }
    }
}

Bitboard leaperAttacks(int leapGroup, int sq) {
    if (leapGroup < 0 || leapGroup >= VARIANT.leapGroupCount) return bbEmptyValue();
    return *leapSlot(leapGroup, sq);
}

Bitboard rayAttacks(int rayGroup, int sq, int dir, Bitboard occupancy) {
    const Ray *ray = rayAt(rayGroup, sq, dir);
    if (!ray || ray->len == 0) return bbEmptyValue();
    if (ray->len - 1 > MAX_RAY_PATTERN_BITS) return scanRay(ray, occupancy);
    return riderSlot(rayGroup, sq, dir)[rayPattern(occupancy, ray)];
}

Bitboard riderAttacks(int rayGroup, int sq, uint16_t mask, Bitboard occupancy) {
    Bitboard attack = bbEmptyValue();
    int dirs = rayGroupDirCount(rayGroup);
    for (int d = 0; d < dirs; d++) {
        if (!(mask & (1u << d))) continue;
        attack = bbOr(attack, rayAttacks(rayGroup, sq, d, occupancy));
    }
    return attack;
}

Bitboard riderAttacksRange(int rayGroup, int sq, uint16_t mask, Bitboard occupancy,
                           int maxRange) {
    if (maxRange <= 0) return riderAttacks(rayGroup, sq, mask, occupancy);

    Bitboard attack = bbEmptyValue();
    int dirs = rayGroupDirCount(rayGroup);
    for (int d = 0; d < dirs; d++) {
        if (!(mask & (1u << d))) continue;
        const Ray *ray = rayAt(rayGroup, sq, d);
        if (!ray) continue;
        for (int i = 0; i < ray->len && i < maxRange; i++) {
            bbSetBit(&attack, ray->squares[i]);
            if (bbTest(occupancy, ray->squares[i])) break;
        }
    }
    return attack;
}

Bitboard cannonAttacks(int rayGroup, int sq, uint16_t mask, Bitboard occupancy) {
    Bitboard attack = bbEmptyValue();
    int dirs = rayGroupDirCount(rayGroup);

    for (int d = 0; d < dirs; d++) {
        if (!(mask & (1u << d))) continue;

        const Ray *ray = rayAt(rayGroup, sq, d);
        if (!ray) continue;

        int i = 0;
        /* Quiet moves stop before the first screen. */
        while (i < ray->len && !bbTest(occupancy, ray->squares[i])) {
            bbSetBit(&attack, ray->squares[i]);
            i++;
        }
        if (i >= ray->len) continue;

        /* Skip the screen, then the next occupied square is a capture target. */
        i++;
        while (i < ray->len && !bbTest(occupancy, ray->squares[i])) i++;
        if (i < ray->len) bbSetBit(&attack, ray->squares[i]);
    }

    return attack;
}

Bitboard grasshopperAttacks(int rayGroup, int sq, uint16_t mask, Bitboard occupancy) {
    Bitboard attack = bbEmptyValue();
    int dirs = rayGroupDirCount(rayGroup);

    for (int d = 0; d < dirs; d++) {
        if (!(mask & (1u << d))) continue;

        const Ray *ray = rayAt(rayGroup, sq, d);
        if (!ray) continue;

        int i = 0;
        while (i < ray->len && !bbTest(occupancy, ray->squares[i])) i++;
        if (i + 1 < ray->len) bbSetBit(&attack, ray->squares[i + 1]);
    }

    return attack;
}

Bitboard nightriderAttacks(int leapGroup, int sq, Bitboard occupancy) {
    Bitboard attack = bbEmptyValue();
    if (leapGroup < 0 || leapGroup >= VARIANT.leapGroupCount) return attack;

    const LeapGroupDef *group = &VARIANT.leapGroups[leapGroup];
    for (int i = 0; i < group->count; i++) {
        int deltaFile = group->deltas[i][0];
        int deltaRank = group->deltas[i][1];
        int next = stepSquare(sq, deltaFile, deltaRank);
        while (next != SQ_NONE) {
            bbSetBit(&attack, next);
            if (bbTest(occupancy, next)) break;
            next = stepSquare(next, deltaFile, deltaRank);
        }
    }

    return attack;
}
