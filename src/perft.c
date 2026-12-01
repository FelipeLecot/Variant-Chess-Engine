#include <stdio.h>

#include "board.h"
#include "movegen.h"
#include "notation.h"
#include "perft.h"

uint64_t perft(Board *board, int depth) {
    if (depth <= 0) return 1;

    Move moves[MAX_MOVES];
    int count = generateLegalMoves(board, moves, MAX_MOVES);

    if (depth == 1) return (uint64_t)count;

    uint64_t total = 0;
    for (int i = 0; i < count; i++) {
        Board child = *board;
        makeMove(&child, &moves[i]);
        total += perft(&child, depth - 1);
    }
    return total;
}

void perftDivide(Board *board, int depth) {
    Move moves[MAX_MOVES];
    int count = generateLegalMoves(board, moves, MAX_MOVES);
    uint64_t total = 0;

    for (int i = 0; i < count; i++) {
        Board child = *board;
        makeMove(&child, &moves[i]);
        uint64_t nodes = depth <= 1 ? 1 : perft(&child, depth - 1);
        char text[16];
        moveToUci(&moves[i], text, sizeof(text));
        printf("%-8s %llu\n", text, (unsigned long long)nodes);
        total += nodes;
    }

    printf("total %llu\n", (unsigned long long)total);
}
