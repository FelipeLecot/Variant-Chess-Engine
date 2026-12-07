/*
 * Texel-tuning features for the selected variant.
 *
 * Reads "fen|white-score" lines (from tools/match.c --positions) and prints a
 * CSV row per position: the game result for White, the piece-square sum for
 * White (no material), and White's count minus Black's count for every
 * non-royal piece type. tools/texel.py fits piece values to these rows.
 *
 *   bin/texelfeat-<variant> < positions.txt > features.csv
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "engine.h"
#include "evaluation.h"
#include "fen.h"
#include "variant.h"

int main(void) {
    engineInit();

    int types[PIECE_TYPE_COUNT], typeCount = 0;
    for (int type = 0; type < PIECE_TYPE_COUNT; type++)
        if (pieceSpec(type)->present && !pieceIsRoyal(type)) types[typeCount++] = type;

    printf("result,pst");
    for (int i = 0; i < typeCount; i++) printf(",%s", pieceSpec(types[i])->name);
    printf("\n");
    printf("value,0");
    for (int i = 0; i < typeCount; i++) printf(",%d", pieceSpec(types[i])->value);
    printf("\n");

    char line[FEN_MAX + 32];
    while (fgets(line, sizeof(line), stdin)) {
        char *bar = strrchr(line, '|');
        if (!bar) continue;
        *bar = '\0';
        double result = atof(bar + 1);

        char error[128];
        Board board;
        if (!parseFen(&board, line, error, sizeof(error))) continue;

        int pst = 0;
        int count[2][PIECE_TYPE_COUNT] = { { 0 } };
        for (int sq = 0; sq < NUM_SQUARES; sq++) {
            int code = board.squares[sq];
            if (code == SQUARE_EMPTY) continue;
            int color = pieceCodeColor(code);
            int type = pieceCodeType(code);
            int score = pieceSquareScore(type, color, sq);
            pst += color == WHITE ? score : -score;
            count[color][type]++;
        }

        printf("%.1f,%d", result, pst);
        for (int i = 0; i < typeCount; i++)
            printf(",%d", count[WHITE][types[i]] - count[BLACK][types[i]]);
        printf("\n");
    }
    engineShutdown();
    return 0;
}
