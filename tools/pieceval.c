/*
 * Mobility model of every piece of the selected variant.
 *
 * For each piece: mean moves on an empty board, mean expected moves at the
 * PST density, whether it is colour-bound, and the piece-square tables that
 * initEvaluation() generated for each colour (rank 8 at the top).
 *
 *   bin/pieceval-<variant> [density=0.35] [--tables]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "engine.h"
#include "evaluation.h"
#include "geometry.h"
#include "variant.h"

/* A piece is colour-bound when it never changes square colour. */
static bool colorBound(int type) {
    for (int sq = 0; sq < NUM_SQUARES; sq++) {
        Bitboard targets = pieceAttacks(type, WHITE, sq, bbEmptyValue());
        while (!bbIsEmpty(targets)) {
            int to = bbLsb(targets);
            bbClearBit(&targets, to);
            int a = (squareFile(sq) + squareRank(sq)) & 1;
            int b = (squareFile(to) + squareRank(to)) & 1;
            if (a != b) return false;
        }
    }
    return true;
}

int main(int argc, char **argv) {
    double density = argc > 1 && argv[1][0] != '-' ? atof(argv[1]) : 0.35;
    bool tables = argc > 1 && strcmp(argv[argc - 1], "--tables") == 0;
    engineInit();

    printf("board %dx%d density %.2f\n", BOARD_FILES, BOARD_RANKS, density);
    printf("%-15s %6s %8s %8s %8s %6s\n", "piece", "value", "empty", "density", "black", "bound");
    for (int type = 0; type < PIECE_TYPE_COUNT; type++) {
        const PieceSpec *spec = pieceSpec(type);
        if (!spec->present) continue;
        printf("%-15s %6d %8.3f %8.3f %8.3f %6s\n", spec->name, spec->value,
               meanMobility(type, WHITE, 0.0), meanMobility(type, WHITE, density),
               meanMobility(type, BLACK, density), colorBound(type) ? "yes" : "no");
    }

    if (!tables) return 0;
    for (int type = 0; type < PIECE_TYPE_COUNT; type++) {
        if (!pieceSpec(type)->present) continue;
        for (int color = 0; color < 2; color++) {
            printf("\n%s (%s)\n", pieceSpec(type)->name, color == WHITE ? "white" : "black");
            for (int rank = BOARD_RANKS - 1; rank >= 0; rank--) {
                for (int file = 0; file < BOARD_FILES; file++)
                    printf("%5d", pieceSquareScore(type, color, fileRankSquare(file, rank)));
                printf("\n");
            }
        }
    }
    return 0;
}
