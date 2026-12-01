#include <stdlib.h>
#include <string.h>

#include "tt.h"

static TTEntry *table = NULL;
static size_t tableCount = 0;

static size_t floorPowerOfTwo(size_t value) {
    size_t result = 1;
    while (result <= value / 2) result <<= 1;
    return result;
}

bool ttInit(size_t megabytes) {
    ttFree();

    if (megabytes == 0) return true;

    size_t bytes = megabytes * 1024 * 1024;
    size_t entries = bytes / sizeof(TTEntry);
    entries = floorPowerOfTwo(entries);
    if (entries < 1024) entries = 1024;

    table = calloc(entries, sizeof(TTEntry));
    if (!table) return false;

    tableCount = entries;
    return true;
}

void ttClear(void) {
    if (table && tableCount) memset(table, 0, tableCount * sizeof(TTEntry));
}

void ttFree(void) {
    free(table);
    table = NULL;
    tableCount = 0;
}

bool ttProbe(uint64_t key, TTEntry *out) {
    if (!table || !tableCount) return false;

    const TTEntry *entry = &table[key & (tableCount - 1)];
    if (entry->flag == TT_EMPTY || entry->key != key) return false;

    *out = *entry;
    return true;
}

void ttStore(const TTEntry *entry) {
    if (!table || !tableCount) return;
    table[entry->key & (tableCount - 1)] = *entry;
}
