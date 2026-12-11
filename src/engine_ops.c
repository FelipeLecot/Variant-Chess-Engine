#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "cJSON.h"
#include "engine.h"
#include "engine_ops.h"
#include "fen.h"
#include "movegen.h"
#include "notation.h"
#include "search.h"
#include "variant.h"

#define ENGINE_MAX_DEPTH 64
#define ENGINE_DEFAULT_DEPTH 5
#define ENGINE_MAX_HISTORY 2048

static const char *jsonStringField(cJSON *root, const char *key, const char *fallback) {
    cJSON *field = cJSON_GetObjectItemCaseSensitive(root, key);
    if (field && cJSON_IsString(field)) return field->valuestring;
    return fallback;
}

static char *renderAndDelete(cJSON *json) {
    char *rendered = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    return rendered;
}

static char *errorJson(const char *message) {
    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "error", message);
    return renderAndDelete(json);
}

static bool loadPosition(Board *board, const char *position) {
    if (!position || position[0] == '\0') {
        *board = boardStart();
        return true;
    }

    char error[128];
    return parseFen(board, position, error, sizeof(error));
}

/* Optional `history` array of FEN strings, oldest first, excluding the
 * request's current position. Position hashes ignore the move clocks, so an
 * old FEN is enough to count repetitions. Longer games keep the newest
 * entries, which are the ones a repetition can still reach. */
static int loadHistory(cJSON *body, uint64_t *hashes, int max) {
    if (!body || max <= 0) return 0;

    cJSON *array = cJSON_GetObjectItemCaseSensitive(body, "history");
    if (!array || !cJSON_IsArray(array)) return 0;

    int total = cJSON_GetArraySize(array);
    int first = total > max ? total - max : 0;
    int count = 0;

    for (int i = first; i < total; i++) {
        cJSON *item = cJSON_GetArrayItem(array, i);
        if (!item || !cJSON_IsString(item)) continue;

        Board board;
        char error[128];
        if (parseFen(&board, item->valuestring, error, sizeof(error)))
            hashes[count++] = board.hash;
    }

    return count;
}

static int countHistory(const uint64_t *hashes, int count, uint64_t hash) {
    int seen = 0;
    for (int i = 0; i < count; i++)
        if (hashes[i] == hash) seen++;
    return seen;
}

static void addGameOverFields(cJSON *json, Board *board,
                              const uint64_t *history, int historyLen) {
    Move moves[MAX_MOVES];
    int count = generateLegalMoves(board, moves, MAX_MOVES);
    bool check = inCheck(board, board->turn);

    cJSON_AddBoolToObject(json, "inCheck", check);

    int status = gameStatus(board, count);
    if (status == GAME_ON) {
        /* The current position is the third occurrence when it already
         * appeared twice before this move/search. */
        if (countHistory(history, historyLen, board->hash) >= 2) {
            cJSON_AddStringToObject(json, "gameOver", "draw");
            cJSON_AddStringToObject(json, "drawReason", "threefold-repetition");
            cJSON_AddNullToObject(json, "winner");
            return;
        }

        cJSON_AddNullToObject(json, "gameOver");
        cJSON_AddNullToObject(json, "drawReason");
        cJSON_AddNullToObject(json, "winner");
        return;
    }

    if (status == GAME_DRAW) {
        const char *reason = count == 0 && !check ? "stalemate"
                           : board->halfmoves >= 100 ? "fifty-move"
                           : "insufficient-material";
        cJSON_AddStringToObject(json, "gameOver",
                                count == 0 && !check ? "stalemate" : "draw");
        cJSON_AddStringToObject(json, "drawReason", reason);
        cJSON_AddNullToObject(json, "winner");
        return;
    }

    const char *winner = status == WHITE_WIN ? "white" : "black";
    const char *reason = (count == 0 && check) ? "checkmate" : "win";
    cJSON_AddStringToObject(json, "gameOver", reason);
    cJSON_AddNullToObject(json, "drawReason");
    cJSON_AddStringToObject(json, "winner", winner);
}

char *engineStart(const char *requestJson) {
    engineInit();

    bool randomMusketeer = false;
    cJSON *body = requestJson ? cJSON_Parse(requestJson) : NULL;
    if (body) {
        cJSON *field = cJSON_GetObjectItemCaseSensitive(body, "randomMusketeer");
        if (field && cJSON_IsBool(field)) randomMusketeer = cJSON_IsTrue(field);
        cJSON_Delete(body);
    }

    Board board = VARIANT.rules.musketeer && randomMusketeer
        ? boardStartMusketeerRandom() : boardStart();
    char fen[FEN_MAX];
    boardToFen(&board, fen, sizeof(fen));

    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "position", fen);
    return renderAndDelete(json);
}

char *engineLegalMoves(const char *requestJson) {
    engineInit();

    cJSON *body = cJSON_Parse(requestJson);
    const char *position = body ? jsonStringField(body, "position", "") : "";
    uint64_t history[ENGINE_MAX_HISTORY];
    int historyLen = loadHistory(body, history, ENGINE_MAX_HISTORY);

    Board board;
    if (!loadPosition(&board, position)) {
        if (body) cJSON_Delete(body);
        return errorJson("invalid-position");
    }

    Move moves[MAX_MOVES];
    int count = generateLegalMoves(&board, moves, MAX_MOVES);

    char fen[FEN_MAX];
    boardToFen(&board, fen, sizeof(fen));

    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "position", fen);

    cJSON *array = cJSON_AddArrayToObject(json, "moves");
    for (int i = 0; i < count; i++) {
        char notation[16];
        moveToUci(&moves[i], notation, sizeof(notation));

        cJSON *move = cJSON_CreateObject();
        cJSON_AddStringToObject(move, "notation", notation);
        cJSON_AddItemToArray(array, move);
    }

    addGameOverFields(json, &board, history, historyLen);
    cJSON_AddStringToObject(json, "generatedBy", "variant-engine-" VARIANT_ID);

    if (body) cJSON_Delete(body);
    return renderAndDelete(json);
}

char *engineApplyMove(const char *requestJson) {
    engineInit();

    cJSON *body = cJSON_Parse(requestJson);
    const char *position = body ? jsonStringField(body, "position", "") : "";
    const char *notation = body ? jsonStringField(body, "notation", "") : "";
    uint64_t history[ENGINE_MAX_HISTORY];
    int historyLen = loadHistory(body, history, ENGINE_MAX_HISTORY);

    Board board;
    if (!loadPosition(&board, position)) {
        if (body) cJSON_Delete(body);
        return errorJson("invalid-position");
    }

    Move move;
    if (!parseUciMove(&board, notation, &move)) {
        if (body) cJSON_Delete(body);
        return errorJson("illegal-or-unknown-move");
    }

    makeMove(&board, &move);

    char fen[FEN_MAX];
    boardToFen(&board, fen, sizeof(fen));

    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "position", fen);
    cJSON_AddStringToObject(json, "sideToMove",
                            board.turn == WHITE ? "white" : "black");
    addGameOverFields(json, &board, history, historyLen);

    if (body) cJSON_Delete(body);
    return renderAndDelete(json);
}

static volatile int g_stop;

void engineRequestStop(void) {
    g_stop = 1;
}

char *engineAnalyze(const char *requestJson) {
    engineInit();

    cJSON *body = cJSON_Parse(requestJson);
    const char *position = body ? jsonStringField(body, "position", "") : "";
    uint64_t history[ENGINE_MAX_HISTORY];
    int historyLen = loadHistory(body, history, ENGINE_MAX_HISTORY);

    int depth = VARIANT.rules.defaultDepth
        ? VARIANT.rules.defaultDepth : ENGINE_DEFAULT_DEPTH;
    long long maxTimeMs = 0;
    if (body) {
        cJSON *depthField = cJSON_GetObjectItemCaseSensitive(body, "depth");
        if (depthField && cJSON_IsNumber(depthField)) depth = depthField->valueint;

        cJSON *timeField = cJSON_GetObjectItemCaseSensitive(body, "maxTimeMs");
        if (timeField && cJSON_IsNumber(timeField))
            maxTimeMs = (long long)timeField->valuedouble;
    }
    if (depth < 1) depth = 1;
    if (depth > ENGINE_MAX_DEPTH) depth = ENGINE_MAX_DEPTH;
    if (maxTimeMs < 0) maxTimeMs = 0;

    Board board;
    if (!loadPosition(&board, position)) {
        if (body) cJSON_Delete(body);
        return errorJson("invalid-position");
    }

    g_stop = 0;
    SearchLimits limits;
    memset(&limits, 0, sizeof(limits));
    limits.depth = depth;
    limits.movetimeMs = maxTimeMs;
    limits.stop = &g_stop;
    limits.historyHashes = history;
    limits.historyCount = historyLen;

    SearchResult result;
    searchPosition(&board, &limits, &result);

    /* Search is side-to-move relative; the contract is white-positive. */
    int evaluation = result.eval;
    if (board.turn == BLACK) evaluation = -evaluation;

    char fen[FEN_MAX];
    boardToFen(&board, fen, sizeof(fen));

    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "position", fen);
    cJSON_AddNumberToObject(json, "depth", depth);
    cJSON_AddNumberToObject(json, "completedDepth", result.completedDepth);
    cJSON_AddNumberToObject(json, "evaluationCentipawns", evaluation);

    if (result.haveMove) {
        char notation[16];
        moveToUci(&result.bestMove, notation, sizeof(notation));

        cJSON *best = cJSON_CreateObject();
        cJSON_AddStringToObject(best, "notation", notation);
        cJSON_AddItemToObject(json, "bestMove", best);
    } else {
        cJSON_AddNullToObject(json, "bestMove");
    }

    addGameOverFields(json, &board, history, historyLen);
    cJSON_AddNumberToObject(json, "nodesSearched", (double)result.nodes);
    cJSON_AddNumberToObject(json, "timeMs", (double)result.timeMs);

    if (body) cJSON_Delete(body);
    return renderAndDelete(json);
}
