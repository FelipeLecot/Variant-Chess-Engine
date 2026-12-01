#ifndef VARIANT_H
#define VARIANT_H

#include <stdbool.h>
#include <stdint.h>

#include "typedefs.h"

/*
 * A variant is data, not code.
 *
 * Everything the engine needs to know about a board shape and its pieces lives
 * in one VariantDef. The core never branches on the variant name; it only reads
 * these tables. That is what makes a new variant a single new file instead of a
 * fork of the engine.
 */

typedef enum {
    MOVEMENT_NONE = 0,
    MOVEMENT_LEAPER,  /* fixed jumps, ignores blockers            */
    MOVEMENT_RIDER,   /* slides along ray directions              */
    MOVEMENT_CANNON,  /* slides quietly, captures over one screen */
    MOVEMENT_PAWN,    /* variant pawn rules                       */
    MOVEMENT_KING     /* leaper plus castling                     */
} MovementKind;

typedef struct {
    const char *name;
    bool present;
    char letter;      /* FEN letter, uppercase; black uses tolower() */
    int value;        /* centipawns                                  */
    uint8_t movement; /* MovementKind                                */
    uint8_t leapGroup;
    uint8_t rayGroup;
    uint16_t rayMask; /* bit i = ray-group direction i               */
} PieceSpec;

typedef struct {
    int count;
    const int8_t (*deltas)[2]; /* (file delta, rank delta) */
} DirectionDef;

typedef struct {
    int count;
    const uint8_t *directions; /* indices into VARIANT.directions */
} RayGroupDef;

typedef struct {
    int count;
    const int8_t (*deltas)[2];
} LeapGroupDef;

typedef struct {
    bool doubleStep;
    bool enPassant;
    int8_t pushDir[2];
    int8_t captureDir[2][2];
    int8_t startRank[2];
    int8_t promotionRank[2];
    int8_t promotionTypes[8];
    int promotionTypeCount;
} PawnRules;

typedef struct {
    bool enabled;
    int8_t kingHome[2];
    int8_t rookHome[2][2]; /* [color][0 = kingside, 1 = queenside] */
    uint8_t rightBit[2][2]; /* [color][0 = kingside, 1 = queenside] */
} CastlingRules;

typedef struct {
    const char *name;
    const char *description;
    const char *startFen;

    PieceSpec pieces[PIECE_TYPE_COUNT];

    DirectionDef directions;
    int leapGroupCount;
    const LeapGroupDef *leapGroups;
    int rayGroupCount;
    const RayGroupDef *rayGroups;

    PawnRules pawns;
    CastlingRules castling;
} VariantDef;

/* Exactly one variant translation unit is linked per build. */
extern const VariantDef VARIANT;

static inline const PieceSpec *pieceSpec(int type) {
    return &VARIANT.pieces[type];
}

static inline bool piecePresent(int type) {
    return type >= 0 && type < PIECE_TYPE_COUNT && VARIANT.pieces[type].present;
}

#endif
