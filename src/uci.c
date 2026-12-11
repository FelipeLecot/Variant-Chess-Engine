#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <pthread.h>

#include "board.h"
#include "config.h"
#include "evaluation.h"
#include "fen.h"
#include "movegen.h"
#include "notation.h"
#include "perft.h"
#include "search.h"
#include "tt.h"
#include "uci.h"
#include "variant.h"

static Board g_board;
static int g_hashMb = 16;

static void printScore(int eval) {
    if (eval > MATE_BOUND) {
        int plies = MATE_SCORE - eval;
        printf("mate %d", (plies + 1) / 2);
    } else if (eval < -MATE_BOUND) {
        int plies = MATE_SCORE + eval;
        printf("mate %d", -((plies + 1) / 2));
    } else {
        printf("cp %d", eval);
    }
}

static void cmdUci(void) {
    printf("id name %s %s (%s)\n", ENGINE_NAME, ENGINE_VERSION, VARIANT.name);
    printf("id author Felipe Lecot\n");
    printf("option name Hash type spin default 16 min 1 max 1024\n");
    printf("uciok\n");
}

static void cmdPosition(char *args) {
    char *movesPart = strstr(args, " moves ");
    if (movesPart) {
        *movesPart = '\0';
        movesPart += 7;
    }

    if (strncmp(args, "startpos", 8) == 0) {
        g_board = boardStart();
    } else if (strncmp(args, "fen ", 4) == 0) {
        g_board = boardFromFen(args + 4);
    } else {
        g_board = boardStart();
    }

    if (!movesPart) return;

    char *save = NULL;
    for (char *token = strtok_r(movesPart, " ", &save);
         token;
         token = strtok_r(NULL, " ", &save)) {
        Move move;
        if (!parseUciMove(&g_board, token, &move)) {
            printf("info string illegal move %s\n", token);
            break;
        }
        makeMove(&g_board, &move);
    }
}

static volatile int g_stop;
static pthread_t g_searchThread;
static int g_searchRunning = 0;
static SearchLimits g_limits;

static void *runSearch(void *arg) {
    (void)arg;
    SearchResult result;
    searchPosition(&g_board, &g_limits, &result);

    unsigned long long nps = result.timeMs > 0
        ? (unsigned long long)result.nodes * 1000ULL / (unsigned long long)result.timeMs
        : 0;

    printf("info depth %d score ", result.completedDepth);
    printScore(result.eval);
    printf(" nodes %llu nps %llu time %lld\n",
           (unsigned long long)result.nodes, nps, result.timeMs);

    if (result.haveMove) {
        char text[16];
        moveToUci(&result.bestMove, text, sizeof(text));
        printf("bestmove %s\n", text);
    } else {
        printf("bestmove 0000\n");
    }
    fflush(stdout);
    return NULL;
}

static void stopSearch(void) {
    if (!g_searchRunning)
        return;
    g_stop = 1;
    pthread_join(g_searchThread, NULL);
    g_searchRunning = 0;
}

static void cmdGo(char *args) {
    SearchLimits limits;
    memset(&limits, 0, sizeof(limits));
    limits.depth = VARIANT.rules.defaultDepth ? VARIANT.rules.defaultDepth : 6;

    char *save = NULL;
    for (char *token = strtok_r(args, " ", &save);
         token;
         token = strtok_r(NULL, " ", &save)) {
        if (strcmp(token, "depth") == 0) {
            token = strtok_r(NULL, " ", &save);
            if (token) limits.depth = atoi(token);
        } else if (strcmp(token, "movetime") == 0) {
            token = strtok_r(NULL, " ", &save);
            if (token) limits.movetimeMs = atoll(token);
        } else if (strcmp(token, "wtime") == 0) {
            token = strtok_r(NULL, " ", &save);
            if (token) limits.wtime = atoll(token);
        } else if (strcmp(token, "btime") == 0) {
            token = strtok_r(NULL, " ", &save);
            if (token) limits.btime = atoll(token);
        } else if (strcmp(token, "winc") == 0) {
            token = strtok_r(NULL, " ", &save);
            if (token) limits.winc = atoll(token);
        } else if (strcmp(token, "binc") == 0) {
            token = strtok_r(NULL, " ", &save);
            if (token) limits.binc = atoll(token);
        } else if (strcmp(token, "movestogo") == 0) {
            token = strtok_r(NULL, " ", &save);
            if (token) limits.movestogo = atoi(token);
        } else if (strcmp(token, "infinite") == 0) {
            limits.depth = MAX_SEARCH_DEPTH;
        }
    }

    stopSearch();
    g_stop = 0;
    limits.stop = &g_stop;
    g_limits = limits;

    if (pthread_create(&g_searchThread, NULL, runSearch, NULL) == 0)
        g_searchRunning = 1;
    else
        runSearch(NULL);
}

static void cmdSetOption(char *args) {
    char *name = strstr(args, "name ");
    char *value = strstr(args, "value ");
    if (!name || !value) return;

    name += 5;
    char *nameEnd = strstr(name, " value ");
    if (nameEnd) *nameEnd = '\0';

    value += 6;
    /* Value_<letter>: the centipawn value of the piece with that FEN letter. */
    if (strncasecmp(name, "Value_", 6) == 0 && name[6]) {
        char letter = (char)toupper((unsigned char)name[6]);
        for (int type = 0; type < PIECE_TYPE_COUNT; type++) {
            if (pieceSpec(type)->present && pieceSpec(type)->letter == letter) {
                setPieceValue(type, atoi(value));
                break;
            }
        }
        return;
    }
    if (strncasecmp(name, "Hash", 4) == 0) {
        int mb = atoi(value);
        if (mb < 1) mb = 1;
        if (mb > 1024) mb = 1024;
        if (ttInit((size_t)mb)) g_hashMb = mb;
    }
}

static void cmdPerft(char *args) {
    bool divide = false;
    char *save = NULL;
    char *token = strtok_r(args, " ", &save);
    if (token && strcmp(token, "divide") == 0) {
        divide = true;
        token = strtok_r(NULL, " ", &save);
    }
    int depth = token ? atoi(token) : 1;
    if (depth < 0) depth = 0;

    if (divide) {
        perftDivide(&g_board, depth);
    } else {
        uint64_t nodes = perft(&g_board, depth);
        printf("perft(%d) = %llu\n", depth, (unsigned long long)nodes);
    }
    fflush(stdout);
}

static void cmdFen(char *args) {
    g_board = boardFromFen(args);
}

void uciLoop(void) {
    g_board = boardStart();
    ttInit((size_t)g_hashMb);

    char line[4096];
    while (fgets(line, sizeof(line), stdin)) {
        size_t len = strlen(line);
        while (len && (line[len - 1] == '\n' || line[len - 1] == '\r'))
            line[--len] = '\0';

        if (strcmp(line, "uci") == 0) {
            cmdUci();
        } else if (strcmp(line, "isready") == 0) {
            printf("readyok\n");
        } else if (strcmp(line, "ucinewgame") == 0) {
            stopSearch();
            ttClear();
            g_board = boardStart();
        } else if (strncmp(line, "position ", 9) == 0) {
            stopSearch();
            cmdPosition(line + 9);
        } else if (strcmp(line, "go") == 0) {
            cmdGo(line + 2);
        } else if (strncmp(line, "go ", 3) == 0) {
            cmdGo(line + 3);
        } else if (strncmp(line, "setoption ", 10) == 0) {
            cmdSetOption(line + 10);
        } else if (strncmp(line, "perft", 5) == 0) {
            cmdPerft(line + 5);
        } else if (strncmp(line, "fen ", 4) == 0) {
            cmdFen(line + 4);
        } else if (strcmp(line, "d") == 0 || strcmp(line, "board") == 0) {
            printBoard(&g_board);
            char fen[FEN_MAX];
            boardToFen(&g_board, fen, sizeof(fen));
            printf("FEN: %s\n", fen);
        } else if (strcmp(line, "eval") == 0) {
            printf("eval white %d, side-to-move %d\n",
                   evaluateWhite(&g_board), evaluateSideToMove(&g_board));
        } else if (strcmp(line, "stop") == 0) {
            stopSearch();
        } else if (strcmp(line, "help") == 0) {
            printf("commands: uci isready ucinewgame position go stop setoption perft fen d eval quit\n");
        } else if (strcmp(line, "quit") == 0) {
            stopSearch();
            break;
        }
        fflush(stdout);
    }
}
