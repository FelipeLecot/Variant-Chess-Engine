#include <emscripten.h>
#include <stdlib.h>

#include "../engine.h"
#include "../engine_ops.h"

/*
 * Browser adapter. It calls the same engine_ops.c functions as the HTTP server,
 * so the WASM build and the native service produce identical JSON.
 *
 * JS must call wasm_free_string() on every string returned here after reading it
 * with UTF8ToString(); the responses are malloc'd in the worker's long-lived heap.
 */

EMSCRIPTEN_KEEPALIVE
void wasm_init(void) {
    engineInit();
}

EMSCRIPTEN_KEEPALIVE
char *wasm_start(const char *requestJson) {
    return engineStart(requestJson);
}

EMSCRIPTEN_KEEPALIVE
char *wasm_legal_moves(const char *requestJson) {
    return engineLegalMoves(requestJson);
}

EMSCRIPTEN_KEEPALIVE
char *wasm_analyze(const char *requestJson) {
    return engineAnalyze(requestJson);
}

EMSCRIPTEN_KEEPALIVE
char *wasm_apply_move(const char *requestJson) {
    return engineApplyMove(requestJson);
}

EMSCRIPTEN_KEEPALIVE
void wasm_free_string(char *ptr) {
    free(ptr);
}
