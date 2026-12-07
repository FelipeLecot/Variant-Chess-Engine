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
    MOVEMENT_LEAPER,           /* fixed jumps, ignores blockers            */
    MOVEMENT_RIDER,            /* slides along ray directions              */
    MOVEMENT_CANNON,           /* slides quietly, captures over one screen */
    MOVEMENT_PAWN,             /* variant pawn rules                       */
    MOVEMENT_KING,             /* leaper plus castling                     */
    MOVEMENT_DIRECTIONAL_RIDER,/* forward/backward ray masks, e.g. falcon  */
    MOVEMENT_GRASSHOPPER,      /* jump one hurdle, land immediately beyond */
    MOVEMENT_NIGHTRIDER,       /* repeated leaper along a straight line    */
    MOVEMENT_BEROLINA_PAWN,    /* diagonal push, straight capture          */
    MOVEMENT_SERGEANT_PAWN     /* pawn-like, never promotes                */
} MovementKind;

/* A piece may combine several movement components. The primary fields on
 * PieceSpec describe the first component; extras add, for example, a knight
 * leap to a rook rider (chancellor) or a second ray mask. */
typedef struct {
    uint8_t movement;
    uint8_t leapGroup;
    uint8_t rayGroup;
    uint16_t rayMask;
    uint8_t maxRange; /* rider range; 0 = unlimited */
    uint16_t forwardMask[2];
    uint16_t backwardMask[2];
} PieceMoveSpec;

typedef struct {
    const char *name;
    bool present;
    bool royal;       /* tracked as a king, even when not PIECE_KING */
    char letter;      /* FEN letter, uppercase; black uses tolower() */
    int value;        /* centipawns                                  */
    uint8_t movement; /* MovementKind                                */
    uint8_t leapGroup;
    uint8_t rayGroup;
    uint16_t rayMask; /* bit i = ray-group direction i               */
    uint8_t maxRange; /* rider range; 0 = unlimited                  */
    uint16_t forwardMask[2];  /* per color, for directional riders */
    uint16_t backwardMask[2];
    PieceMoveSpec extraMoves[4];
    uint8_t extraMoveCount;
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
    uint8_t noDoubleStepMask; /* bit color: that side cannot double-step */
    uint8_t maxInitialStep;   /* longest first move; 0 means doubleStep ? 2 : 1 */
    uint8_t pushCount[2];
    int8_t pushDir[2][2];
    uint8_t captureCount[2];
    int8_t captureDir[2][2];
    int8_t startRank[2];
    int8_t promotionRank[2];
    int8_t promotionTypes[8];
    int promotionTypeCount;
    /* Wildebeest: a pawn may advance any distance while the destination
     * stays in its own half. freeAdvanceMaxRank is the last rank the pawn may
     * reach in its push direction: the top of White's half, the bottom of
     * Black's half. */
    bool freeAdvance;
    int8_t freeAdvanceMaxRank[2];
    /* Grand Chess: promotion is optional on an earlier rank. */
    bool optionalPromotion;
    int8_t optionalPromotionRank[2];
} PawnRules;

typedef enum {
    WIN_STANDARD = 0,
    WIN_ELIMINATION,   /* one side wins by eliminating the other's pieces */
    WIN_KING_OF_THE_HILL,
    WIN_THREE_CHECK,
    WIN_ANTICHESS,     /* the side with no legal move or no pieces wins */
    WIN_ATOMIC,        /* a destroyed king loses; there is no checkmate */
    WIN_ALL_KINGS      /* a side loses when its last king is captured */
} WinCondition;

typedef enum {
    START_FIXED = 0,
    START_CHESS960,
    START_RANDOM_ARMY
} StartMode;

typedef struct {
    bool kingless[2];       /* side has no royal king                    */
    uint8_t winCondition;   /* WinCondition                             */
    int8_t eliminationWinner; /* color that wins by elimination            */
    bool falconHunter;      /* reserve entry rules                       */
    bool threeCheck;        /* track checks and win at three             */
    bool musketeer;         /* two reserve pieces gate from the back rank */
    bool forcedCapture;     /* a capture must be played when one exists  */
    bool captureKing;       /* kings are ordinary targets                 */
    bool atomic;            /* captures explode, a dead king loses       */
    bool andernach;         /* a capturing piece changes colour          */
    bool crazyhouse;        /* captured pieces go to hand and may drop   */
    bool duck;              /* every turn also moves the neutral duck    */
    bool absorption;        /* pieces accumulate captured capabilities   */
    bool cheskers;          /* checkers jumps, multiple capturable kings */
    bool seirawan;          /* two in-hand pieces gate from the back rank */
    uint16_t gateMask[2];   /* per colour: files that can open a gate      */
    bool promotionPool;     /* promote only to a previously captured piece */
    bool stratomic;         /* missile launch turns                    */
    uint8_t defaultDepth;   /* per-mode search default, 0 = engine default */
    StartMode startMode;
    uint8_t randomPool[16]; /* piece types for START_RANDOM_ARMY         */
    uint8_t randomPoolCount;
} VariantRules;

typedef enum {
    CASTLE_STYLE_CLASSIC = 0, /* king two squares toward the rook */
    CASTLE_STYLE_CHESS960     /* king to g/c file, rook to f/d file */
} CastlingStyle;

typedef struct {
    bool enabled;
    uint8_t style;          /* CastlingStyle */
    uint8_t kingCount[2];   /* royal kings per side, usually 1 */
    int16_t kingHome[2][MAX_KINGS];
    /* [color][king slot][0 = kingside, 1 = queenside] */
    int16_t rookHome[2][MAX_KINGS][2];
    uint16_t rightBit[2][MAX_KINGS][2];
    /* Optional explicit destinations (Janus, Bear, Embassy). */
    bool customTargets;
    int16_t kingTo[2][MAX_KINGS][2];
    int16_t rookTo[2][MAX_KINGS][2];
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
    PawnRules berolinaPawns;
    PawnRules sergeantPawns;
    CastlingRules castling;
    VariantRules rules;
} VariantDef;

/* Exactly one variant translation unit is linked per build. */
extern const VariantDef VARIANT;

static inline const PieceSpec *pieceSpec(int type) {
    return &VARIANT.pieces[type];
}

static inline bool pieceIsRoyal(int type) {
    if (type == PIECE_KING) return true;
    if (type < 0 || type >= PIECE_TYPE_COUNT) return false;
    return VARIANT.pieces[type].present && VARIANT.pieces[type].royal;
}

static inline bool piecePresent(int type) {
    return type >= 0 && type < PIECE_TYPE_COUNT && VARIANT.pieces[type].present;
}

#endif
