#include "bitboard.h"
#include "board.h"
#include "engine.h"
#include "evaluation.h"
#include "geometry.h"
#include "tt.h"
#include "zobrist.h"

#define DEFAULT_HASH_MB 16

static bool g_initialized = false;

void engineInit(void) {
    if (g_initialized) return;

    initBitboards();
    initGeometry();
    initAttackTables();
    initZobrist();
    initEvaluation();
    ttInit(DEFAULT_HASH_MB);
    g_initialized = true;
}

void engineShutdown(void) {
    if (!g_initialized) return;

    freeGeometry();
    ttFree();
    g_initialized = false;
}
