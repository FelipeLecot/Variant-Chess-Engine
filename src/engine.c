#include "bitboard.h"
#include "engine.h"
#include "evaluation.h"
#include "geometry.h"
#include "tt.h"
#include "zobrist.h"

#define DEFAULT_HASH_MB 16

void engineInit(void) {
    initBitboards();
    initGeometry();
    initZobrist();
    initEvaluation();
    ttInit(DEFAULT_HASH_MB);
}

void engineShutdown(void) {
    freeGeometry();
    ttFree();
}
