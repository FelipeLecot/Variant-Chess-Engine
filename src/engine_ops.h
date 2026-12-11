#ifndef ENGINE_OPS_H
#define ENGINE_OPS_H

#include <stdbool.h>

/*
 * JSON-in / JSON-out engine operations shared by the native HTTP server and the
 * WASM build. Keeping one implementation means the browser and the server can
 * never disagree about legality, game-over, or search output.
 *
 * Positions are variant FEN strings (see docs/VARIANTS.md). Moves are long
 * algebraic with a promotion suffix: q, r, b, n, c, e. A bare promotion move
 * auto-queens. Every entry point calls engineInit(), which is idempotent.
 *
 * Each function returns a malloc'd JSON string. The caller frees it.
 */

/* Request: {}.
 * Response: { "position" }. Returns the variant's fixed start, or a fresh
 * random start for Chess960 / Really Bad Chess. */
char *engineStart(const char *requestJson);

/* Request: { "position": <fen> }.
 * Response: { "position", "moves": [ { "notation" } ], "gameOver", "winner",
 *             "inCheck", "generatedBy" }. */
char *engineLegalMoves(const char *requestJson);

/* Request: { "position", "notation" }.
 * Success: { "position", "sideToMove", "gameOver", "winner", "inCheck" }.
 * Rejection: { "error": "illegal-or-unknown-move" } with HTTP 200. */
char *engineApplyMove(const char *requestJson);

/* Ask the running analyze call to stop after its current deepening iteration.
 * The first iteration is never aborted, so the caller still gets a legal move. */
void engineRequestStop(void);

/* Request: { "position", "depth"?: int, "maxTimeMs"?: long }.
 * Response: { "position", "depth", "completedDepth", "evaluationCentipawns",
 *             "bestMove", "gameOver", "winner", "inCheck", "nodesSearched",
 *             "timeMs" }. */
char *engineAnalyze(const char *requestJson);

#endif
