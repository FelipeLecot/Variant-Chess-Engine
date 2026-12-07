/*
 * Perft regression suite over middlegame positions.
 *
 * Start positions have almost no captures, so a start-position perft does not
 * exercise blockers, screens or explosions much. This tool plays deterministic
 * random games from the variant's start FEN and runs perft at fixed plies along
 * each game. Two builds that print the same lines generate the same moves.
 *
 *   bin/perftsuite-<variant> [games=8] [depth=3] [seed=1]
 */
#include <stdio.h>
#include <stdlib.h>

#include "board.h"
#include "engine.h"
#include "fen.h"
#include "movegen.h"
#include "perft.h"
#include "variant.h"

static uint64_t rngState;

static uint64_t nextRandom(void) {
    uint64_t z = (rngState += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

int main(int argc, char **argv) {
    int games = argc > 1 ? atoi(argv[1]) : 8;
    int depth = argc > 2 ? atoi(argv[2]) : 3;
    rngState = argc > 3 ? strtoull(argv[3], NULL, 10) : 1;

    engineInit();
    static const int samplePlies[] = { 8, 16, 24, 32, 40, 56, 72 };
    const int sampleCount = (int)(sizeof(samplePlies) / sizeof(samplePlies[0]));
    uint64_t total = 0;

    for (int game = 0; game < games; game++) {
        Board board = boardFromFen(VARIANT.startFen);
        int next = 0;
        for (int ply = 0; next < sampleCount; ply++) {
            Move moves[MAX_MOVES];
            int count = generateLegalMoves(&board, moves, MAX_MOVES);
            if (gameStatus(&board, count) != GAME_ON || count == 0) break;

            if (ply == samplePlies[next]) {
                char fen[FEN_MAX];
                boardToFen(&board, fen, sizeof(fen));
                uint64_t nodes = perft(&board, depth);
                total += nodes;
                printf("%d %d %llu %s\n", game, ply, (unsigned long long)nodes, fen);
                next++;
            }
            makeMove(&board, &moves[nextRandom() % (uint64_t)count]);
        }
    }

    printf("total %llu\n", (unsigned long long)total);
    engineShutdown();
    return 0;
}
