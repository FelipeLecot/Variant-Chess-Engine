#ifndef SEARCH_H
#define SEARCH_H

#include <stdbool.h>

#include "typedefs.h"

#define MATE_SCORE 30000
#define MATE_BOUND (MATE_SCORE - 1000)

typedef struct {
    int depth;              /* 0 = use the default */
    long long movetimeMs;   /* 0 = no fixed budget */
    long long wtime;
    long long btime;
    long long winc;
    long long binc;
    int movestogo;

    /* Position hashes from before the search root, oldest first. A third
     * occurrence of the same position is a draw. May be NULL/0. */
    const uint64_t *historyHashes;
    int historyCount;
} SearchLimits;

typedef struct {
    Move bestMove;
    int eval;              /* side-to-move relative */
    int completedDepth;
    uint64_t nodes;
    long long timeMs;
    bool haveMove;
} SearchResult;

void searchPosition(const Board *board, const SearchLimits *limits, SearchResult *out);

#endif
