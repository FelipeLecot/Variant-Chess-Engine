/*
 * Search cost and effective branching factor per depth.
 *
 * Runs a search from a position at depth 1..N with an empty transposition
 * table each time, and prints the node total, the time, and the ratio to the
 * previous depth. The ratio is the effective branching factor: alpha-beta
 * makes a search of depth d cost about b_eff * (depth d-1). The ideal with
 * perfect move ordering is sqrt(b).
 *
 *   bin/branching-<variant> [depth=5] [FEN]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "engine.h"
#include "fen.h"
#include "search.h"
#include "tt.h"
#include "variant.h"

int main(int argc, char **argv) {
    int maxDepth = argc > 1 ? atoi(argv[1]) : 5;
    engineInit();
    Board board = argc > 2 ? boardFromFen(argv[2]) : boardFromFen(VARIANT.startFen);

    /* Start-position move count: the raw branching factor. */
    SearchLimits limits;
    memset(&limits, 0, sizeof(limits));
    limits.depth = 1;
    SearchResult result;
    ttClear();
    searchPosition(&board, &limits, &result);
    unsigned long long previous = 0;
    printf("%-10s %8s %10s %8s %8s\n", "depth", "nodes", "ms", "nps", "ratio");
    for (int depth = 1; depth <= maxDepth; depth++) {
        limits.depth = depth;
        ttClear();
        searchPosition(&board, &limits, &result);
        double ratio = previous ? (double)result.nodes / (double)previous : 0.0;
        double nps = result.timeMs > 0 ? (double)result.nodes * 1000.0 / (double)result.timeMs
                                       : 0.0;
        printf("%-10d %8llu %10lld %8.0f %8.2f\n", depth,
               (unsigned long long)result.nodes, result.timeMs, nps, ratio);
        previous = result.nodes;
    }
    engineShutdown();
    return 0;
}
