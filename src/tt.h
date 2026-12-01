#ifndef TT_H
#define TT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "typedefs.h"

typedef enum {
    TT_EMPTY = 0,
    TT_EXACT,
    TT_LOWER,
    TT_UPPER
} TTFlag;

typedef struct {
    uint64_t key;
    int32_t eval;
    int16_t depth;
    uint8_t flag; /* TTFlag */
    uint8_t pad[3];
    Move best;
} TTEntry;

/* Allocates a direct-mapped table of roughly `megabytes`. Returns false when
 * the allocation fails; the engine then simply runs without a table. */
bool ttInit(size_t megabytes);
void ttClear(void);
void ttFree(void);

bool ttProbe(uint64_t key, TTEntry *out);
void ttStore(const TTEntry *entry);

#endif
