/*
 * Dumps the alpha-beta tree of one search.
 *
 * Built with -DSEARCH_TRACE. Prints one JSON object per node, in pre-order,
 * then a summary line. A node holds the move that led to it, its window, its
 * score, how many of its moves were searched, and whether it failed high, was
 * answered by the transposition table, or is a quiescence node.
 *
 *   bin/treedump-<variant> FEN DEPTH [L=cp,L=cp,...] [--summary]
 *
 * The optional third argument replaces piece values by FEN letter, so one
 * binary can compare two value tables on the same position.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "engine.h"
#include "evaluation.h"
#include "fen.h"
#include "notation.h"
#include "search.h"
#include "tt.h"
#include "variant.h"

#define MAX_NODES 4000000

typedef struct {
    int parent;
    int ply;
    int depth;
    bool quiescence;
    int alpha, beta, score;
    int moveCount, searched;
    bool cutoff, ttCut;
    char move[16];
} Node;

static Node *nodes;
static int nodeCount;
static int stack[MAX_SEARCH_DEPTH * 4];
static int top;

static void hook(const SearchTraceEvent *e, void *user) {
    (void)user;
    if (e->enter) {
        if (nodeCount >= MAX_NODES) return;
        Node *n = &nodes[nodeCount];
        memset(n, 0, sizeof(*n));
        n->parent = top > 0 ? stack[top - 1] : -1;
        n->ply = e->ply;
        n->depth = e->depth;
        n->quiescence = e->quiescence;
        n->alpha = e->alpha;
        n->beta = e->beta;
        if (e->ply > 0) moveToUci(&e->move, n->move, sizeof(n->move));
        stack[top++] = nodeCount++;
    } else {
        if (top == 0) return;
        Node *n = &nodes[stack[--top]];
        n->score = e->score;
        n->moveCount = e->moveCount;
        n->searched = e->searched;
        n->cutoff = e->cutoff;
        n->ttCut = e->ttCut;
    }
}

static void applyValues(const char *spec) {
    char copy[256];
    snprintf(copy, sizeof(copy), "%s", spec);
    for (char *item = strtok(copy, ","); item; item = strtok(NULL, ",")) {
        if (!item[0] || item[1] != '=') continue;
        char letter = (char)toupper((unsigned char)item[0]);
        for (int type = 0; type < PIECE_TYPE_COUNT; type++)
            if (pieceSpec(type)->present && pieceSpec(type)->letter == letter)
                setPieceValue(type, atoi(item + 2));
    }
}

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: %s FEN DEPTH [L=cp,...] [--summary]\n", argv[0]);
        return 2;
    }
    bool summaryOnly = strcmp(argv[argc - 1], "--summary") == 0;
    engineInit();
    if (argc > 3 && strcmp(argv[3], "--summary") != 0) applyValues(argv[3]);

    nodes = calloc(MAX_NODES, sizeof(Node));
    Board board = boardFromFen(argv[1]);
    SearchLimits limits;
    memset(&limits, 0, sizeof(limits));
    limits.depth = atoi(argv[2]);

    ttClear();
    searchSetTrace(hook, NULL);
    SearchResult result;
    searchPosition(&board, &limits, &result);
    searchSetTrace(NULL, NULL);
    if (nodeCount == 0) {
        fprintf(stderr, "no trace nodes\n");
        return 1;
    }

    /* The last iteration starts at the last root node. */
    int root = 0;
    for (int i = 0; i < nodeCount; i++)
        if (nodes[i].parent < 0) root = i;

    int main = 0, quiet = 0, cuts = 0, firstMoveCuts = 0, ttCuts = 0, standPat = 0;
    int perPly[MAX_SEARCH_DEPTH] = { 0 };
    for (int i = root; i < nodeCount; i++) {
        const Node *n = &nodes[i];
        if (n->quiescence) quiet++; else main++;
        if (n->ply < MAX_SEARCH_DEPTH) perPly[n->ply]++;
        if (n->ttCut) ttCuts++;
        /* A cutoff with no move searched is a stand-pat at the horizon. */
        if (n->cutoff && n->searched == 0) {
            standPat++;
        } else if (n->cutoff) {
            cuts++;
            if (n->searched == 1) firstMoveCuts++;
        }
        if (!summaryOnly) {
            printf("{\"id\":%d,\"parent\":%d,\"ply\":%d,\"depth\":%d,\"q\":%s,"
                   "\"move\":\"%s\",\"alpha\":%d,\"beta\":%d,\"score\":%d,"
                   "\"moves\":%d,\"searched\":%d,\"cutoff\":%s,\"tt\":%s}\n",
                   i - root, n->parent < 0 ? -1 : n->parent - root, n->ply, n->depth,
                   n->quiescence ? "true" : "false", n->move, n->alpha, n->beta,
                   n->score, n->moveCount, n->searched, n->cutoff ? "true" : "false",
                   n->ttCut ? "true" : "false");
        }
    }

    char best[16] = "0000";
    if (result.haveMove) moveToUci(&result.bestMove, best, sizeof(best));
    printf("{\"summary\":true,\"best\":\"%s\",\"eval\":%d,\"depth\":%d,"
           "\"allIterations\":%llu,\"lastIteration\":%d,\"main\":%d,\"quiescence\":%d,"
           "\"cutoffs\":%d,\"firstMoveCutoffs\":%d,\"standPat\":%d,\"ttCutoffs\":%d,"
           "\"perPly\":[",
           best, result.eval, result.completedDepth, (unsigned long long)result.nodes,
           nodeCount - root, main, quiet, cuts, firstMoveCuts, standPat, ttCuts);
    for (int p = 0; p < MAX_SEARCH_DEPTH && perPly[p]; p++)
        printf("%s%d", p ? "," : "", perPly[p]);
    printf("]}\n");
    engineShutdown();
    return 0;
}
