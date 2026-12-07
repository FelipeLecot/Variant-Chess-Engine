/*
 * Fits piece values to game results (Texel tuning).
 *
 * Input is the CSV from tools/texelfeat.c: a header of piece names, a row of
 * the engine's current values, then one row per position with the game result
 * for White, the piece-square sum, and White-minus-Black counts.
 *
 * The model is the engine's evaluation without search:
 *
 *   eval = pst + sum(value[t] * count[t])
 *   P(White wins) = 1 / (1 + 10^(-K * eval / 400))
 *
 * K is fitted with the engine's values, then the values are fitted by
 * coordinate descent (a golden-section search per piece), with the pawn fixed
 * at 100 and types that appear in fewer than --min-count positions left
 * alone.
 *
 *   bin/texelfit-<variant> features.csv [--min-count 200] [--passes 4]
 */
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_TYPES 40
#define MAX_POSITIONS 400000
#define MAX_LINE 4096

typedef struct {
    float result;
    float pst;
    int16_t count[MAX_TYPES];
} Position;

static int typeCount;
static char names[MAX_TYPES][64];
static int startValue[MAX_TYPES];
static Position *positions;
static int positionCount;
static int fixedType[MAX_TYPES];
static int seen[MAX_TYPES];

static double sigmoid(double k, double eval) {
    return 1.0 / (1.0 + pow(10.0, -k * eval / 400.0));
}

static double mse(double k, const int *value) {
    double sum = 0.0;
    for (int i = 0; i < positionCount; i++) {
        const Position *p = &positions[i];
        double eval = p->pst;
        for (int t = 0; t < typeCount; t++) eval += value[t] * p->count[t];
        double e = p->result - sigmoid(k, eval);
        sum += e * e;
    }
    return sum / positionCount;
}

static double fitK(const int *value) {
    double lo = 0.05, hi = 3.0;
    for (int i = 0; i < 60; i++) {
        double a = lo + (hi - lo) / 3.0, b = hi - (hi - lo) / 3.0;
        if (mse(a, value) < mse(b, value)) hi = b; else lo = a;
    }
    return (lo + hi) / 2.0;
}

static double bestPerType(double k, int *value, int type) {
    double lo = value[type] * 0.25, hi = value[type] * 2.0 + 50;
    int saved = value[type];
    for (int i = 0; i < 40; i++) {
        double a = lo + (hi - lo) / 3.0, b = hi - (hi - lo) / 3.0;
        value[type] = (int)(a + 0.5);
        double ea = mse(k, value);
        value[type] = (int)(b + 0.5);
        double eb = mse(k, value);
        if (ea < eb) hi = b; else lo = a;
    }
    value[type] = saved;
    return (lo + hi) / 2.0;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s features.csv [--min-count N] [--passes N]\n", argv[0]);
        return 2;
    }
    int minCount = 200, passes = 4;
    bool json = false;
    for (int i = 2; i < argc; i++) {
        if (i + 1 < argc && strcmp(argv[i], "--min-count") == 0) minCount = atoi(argv[++i]);
        if (i + 1 < argc && strcmp(argv[i], "--passes") == 0) passes = atoi(argv[++i]);
        if (strcmp(argv[i], "--json") == 0) json = true;
    }

    FILE *f = fopen(argv[1], "r");
    if (!f) { perror(argv[1]); return 1; }
    char line[MAX_LINE];
    if (!fgets(line, sizeof(line), f)) return 1;
    {
        char *save = NULL;
        char *tok = strtok_r(line, ",\n", &save);   /* "result,pst" */
        tok = strtok_r(NULL, ",\n", &save);
        while ((tok = strtok_r(NULL, ",\n", &save)) && typeCount < MAX_TYPES) {
            snprintf(names[typeCount++], sizeof(names[0]), "%s", tok);
        }
    }
    if (!fgets(line, sizeof(line), f)) return 1;
    {
        char *save = NULL;
        strtok_r(line, ",\n", &save);
        strtok_r(NULL, ",\n", &save);
        for (int t = 0; t < typeCount; t++) {
            char *tok = strtok_r(NULL, ",\n", &save);
            startValue[t] = tok ? atoi(tok) : 0;
        }
    }

    positions = malloc(sizeof(Position) * MAX_POSITIONS);
    while (fgets(line, sizeof(line), f) && positionCount < MAX_POSITIONS) {
        Position *p = &positions[positionCount];
        memset(p, 0, sizeof(*p));
        char *save = NULL;
        char *tok = strtok_r(line, ",\n", &save);
        if (!tok) continue;
        p->result = (float)atof(tok);
        tok = strtok_r(NULL, ",\n", &save);
        p->pst = (float)(tok ? atof(tok) : 0.0);
        for (int t = 0; t < typeCount; t++) {
            tok = strtok_r(NULL, ",\n", &save);
            p->count[t] = (int16_t)(tok ? atoi(tok) : 0);
            if (p->count[t]) seen[t]++;
        }
        positionCount++;
    }
    fclose(f);
    if (positionCount == 0) {
        fprintf(stderr, "no positions\n");
        return 1;
    }

    for (int t = 0; t < typeCount; t++)
        fixedType[t] = startValue[t] >= 20000 || strcmp(names[t], "pawn") == 0;

    int value[MAX_TYPES];
    memcpy(value, startValue, sizeof(value));
    double k = fitK(value);
    double before = mse(k, value);
    int fitted[MAX_TYPES] = { 0 };

    for (int pass = 0; pass < passes; pass++) {
        for (int t = 0; t < typeCount; t++) {
            if (fixedType[t] || seen[t] < minCount) continue;
            value[t] = (int)(bestPerType(k, value, t) + 0.5);
            fitted[t] = 1;
        }
        k = fitK(value);
    }
    double after = mse(k, value);

    if (json) {
        printf("{\"positions\":%d,\"k\":%.4f,\"mseBefore\":%.6f,\"mseAfter\":%.6f,\"pieces\":[",
               positionCount, k, before, after);
        for (int t = 0; t < typeCount; t++)
            printf("%s{\"name\":\"%s\",\"engine\":%d,\"fitted\":%d,\"positions\":%d}",
                   t ? "," : "", names[t], startValue[t],
                   fitted[t] ? value[t] : startValue[t], seen[t]);
        printf("]}\n");
        free(positions);
        return 0;
    }
    printf("positions %d  K %.3f  mse %.5f -> %.5f\n", positionCount, k, before, after);
    printf("%-20s %8s %8s %10s\n", "piece", "engine", "fitted", "positions");
    for (int t = 0; t < typeCount; t++) {
        const char *mark = fixedType[t] ? "  (fixed)" : (seen[t] < minCount ? "  (few)" : "");
        printf("%-20s %8d %8d %10d%s\n", names[t], startValue[t],
               fitted[t] ? value[t] : startValue[t], seen[t], mark);
    }
    free(positions);
    return 0;
}
