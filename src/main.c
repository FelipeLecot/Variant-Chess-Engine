#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "board.h"
#include "config.h"
#include "engine.h"
#include "fen.h"
#include "notation.h"
#include "perft.h"
#include "search.h"
#include "uci.h"
#include "variant.h"

static long long nowMs(void) {
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
}

static void printVersion(void) {
    printf("%s %s variant=%s board=%dx%d\n",
           ENGINE_NAME, ENGINE_VERSION, VARIANT.name, BOARD_FILES, BOARD_RANKS);
}

static int runBench(void) {
    Board board = boardStart();
    printf("%s %s variant=%s\n", ENGINE_NAME, ENGINE_VERSION, VARIANT.name);

    /* Duck Chess multiplies every move by the empty squares: its perft(4) is
     * about 10^11 nodes, far past a smoke test. */
    int maxPerft = VARIANT.rules.duck ? 2 : 4;
    for (int depth = 1; depth <= maxPerft; depth++) {
        long long start = nowMs();
        uint64_t nodes = perft(&board, depth);
        long long elapsed = nowMs() - start;
        printf("perft %d = %llu (%lld ms)\n", depth,
               (unsigned long long)nodes, elapsed);
    }

    SearchLimits limits;
    memset(&limits, 0, sizeof(limits));
    limits.depth = VARIANT.rules.defaultDepth ? VARIANT.rules.defaultDepth : 5;

    SearchResult result;
    searchPosition(&board, &limits, &result);

    char move[16] = "0000";
    if (result.haveMove) moveToUci(&result.bestMove, move, sizeof(move));

    printf("search depth %d eval %d best %s nodes %llu time %lld\n",
           result.completedDepth, result.eval, move,
           (unsigned long long)result.nodes, result.timeMs);
    return 0;
}

int main(int argc, char **argv) {
    engineInit();

    if (argc > 1) {
        if (strcmp(argv[1], "--version") == 0 || strcmp(argv[1], "version") == 0) {
            printVersion();
            engineShutdown();
            return 0;
        }

        if (strcmp(argv[1], "bench") == 0) {
            int code = runBench();
            engineShutdown();
            return code;
        }

        if (strcmp(argv[1], "perft") == 0) {
            int depth = argc > 2 ? atoi(argv[2]) : 4;
            Board board = argc > 3 ? boardFromFen(argv[3]) : boardStart();

            long long start = nowMs();
            uint64_t nodes = perft(&board, depth);
            long long elapsed = nowMs() - start;

            printf("perft(%d) = %llu in %lld ms\n", depth,
                   (unsigned long long)nodes, elapsed);
            engineShutdown();
            return 0;
        }

        if (strcmp(argv[1], "divide") == 0) {
            int depth = argc > 2 ? atoi(argv[2]) : 1;
            Board board = argc > 3 ? boardFromFen(argv[3]) : boardStart();
            perftDivide(&board, depth);
            engineShutdown();
            return 0;
        }
    }

    uciLoop();
    engineShutdown();
    return 0;
}
