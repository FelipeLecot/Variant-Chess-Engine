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

    /* Set by the UCI front end to abort the search. The first deepening
     * iteration ignores it so a stop always yields a legal move. */
    volatile int *stop;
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

#ifdef SEARCH_TRACE
/* Search tree tracing for tools/treedump.c. Builds with -DSEARCH_TRACE call
 * the hook when a node is entered and left; other builds have no hook. */
typedef struct {
    bool enter;          /* true on entry, false on exit */
    bool quiescence;
    int ply;
    int depth;           /* remaining depth; 0 in quiescence */
    int alpha, beta;     /* window on entry */
    int score;           /* exit: the node's score */
    int moveCount;       /* exit: moves generated */
    int searched;        /* exit: moves searched before a cutoff or the end */
    bool cutoff;         /* exit: a move reached beta */
    bool ttCut;          /* exit: answered by the transposition table */
    Move move;           /* the move that led to this node (ply > 0) */
} SearchTraceEvent;

void searchSetTrace(void (*hook)(const SearchTraceEvent *event, void *user), void *user);
#endif

#endif
