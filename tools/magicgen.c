/*
 * Prints the ray-magic block of src/ray_magics.h for the selected board.
 *
 * The engine searches a magic for every ray that has no stored one, so this
 * build must start from a header without a block for its board shape.
 * scripts/gen-ray-magics.sh does that for every shape and writes the header.
 *
 *   bin/magicgen-<variant>
 */
#include <stdio.h>
#include <stdlib.h>

#include "engine.h"
#include "geometry.h"
#include "variant.h"

int main(void) {
    engineInit();
    MagicStats stats = geometryMagicStats();
    if (stats.extraBits) {
        fprintf(stderr, "%d rays needed an extra index bit; stored magics assume none\n",
                stats.extraBits);
        return 1;
    }

    const RayGroupDef *group = &VARIANT.rayGroups[0];
    printf("#if BOARD_FILES == %d && BOARD_RANKS == %d\n", BOARD_FILES, BOARD_RANKS);
    printf("#define HAVE_RAY_MAGICS 1\n");
    printf("/* %zu table entries, %ld candidates tried. */\n",
           stats.tableEntries, stats.searchTries);
    printf("static const int8_t RAY_MAGIC_DELTAS[%d][2] = {\n   ", group->count);
    for (int d = 0; d < group->count; d++) {
        const int8_t *delta = VARIANT.directions.deltas[group->directions[d]];
        printf(" { %d, %d }%s", delta[0], delta[1], d + 1 < group->count ? "," : "");
    }
    printf("\n};\n");
    printf("static const uint64_t RAY_MAGIC_DATA[%d][NUM_SQUARES][BB_WORDS] = {\n",
           group->count);
    for (int d = 0; d < group->count; d++) {
        printf("    {\n");
        for (int sq = 0; sq < NUM_SQUARES; sq++) {
            const RayMagic *m = rayMagicAt(0, sq, d);
            printf("        {");
            for (int w = 0; w < BB_WORDS; w++)
                printf(" 0x%016llxULL%s", (unsigned long long)m->magic[w],
                       w + 1 < BB_WORDS ? "," : "");
            printf(" }%s\n", sq + 1 < NUM_SQUARES ? "," : "");
        }
        printf("    }%s\n", d + 1 < group->count ? "," : "");
    }
    printf("};\n#endif\n\n");
    engineShutdown();
    return 0;
}
