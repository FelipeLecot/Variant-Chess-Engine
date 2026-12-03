#ifndef TYPEDEFS_H
#define TYPEDEFS_H

#include <stdbool.h>
#include <stdint.h>

#include "bitboard.h"
#include "config.h"

/* Colors double as array indices: pieces[color][type]. */
enum Color { WHITE = 0, BLACK = 1 };

/*
 * One fixed piece-type enum for every variant.
 *
 * A variant marks the types it actually uses as present in its PieceSpec table.
 * Keeping the enum stable means adding a piece never renumbers the others, and
 * the search/eval code can iterate all types without variant #ifdefs.
 */
enum PieceType {
    PIECE_PAWN = 0,
    PIECE_KNIGHT,
    PIECE_BISHOP,
    PIECE_ROOK,
    PIECE_QUEEN,
    PIECE_KING,
    PIECE_CANNON,
    PIECE_ELEPHANT,
    /* Extended pieces used by the 8x8 fairy variants. */
    PIECE_BEROLINA,
    PIECE_FALCON,
    PIECE_HUNTER,
    PIECE_CHANCELLOR,
    PIECE_ARCHBISHOP,
    PIECE_AMAZON,
    PIECE_GRASSHOPPER,
    PIECE_NIGHTRIDER,
    PIECE_CAMEL,
    PIECE_ZEBRA,
    PIECE_WAZIR,
    PIECE_FERZ,
    PIECE_COMMONER,
    /* Musketeer Chess pieces. */
    PIECE_LEOPARD,
    PIECE_UNICORN,
    PIECE_HAWK,
    PIECE_FORTRESS,
    PIECE_SPIDER,
    PIECE_TYPE_COUNT
};

#define PIECE_NONE 255
#define SQ_NONE    (-1)

/* Board.squares holds color * PIECE_TYPE_COUNT + type, or SQUARE_EMPTY. */
#define SQUARE_EMPTY 255

/* Castling-right bits. */
enum {
    CASTLE_WK = 1,
    CASTLE_WQ = 2,
    CASTLE_BK = 4,
    CASTLE_BQ = 8
};

enum MoveFlag {
    MOVE_CAPTURE     = 1 << 0,
    MOVE_ENPASSANT   = 1 << 1,
    MOVE_CASTLE      = 1 << 2,
    MOVE_DOUBLE_PUSH = 1 << 3,
    MOVE_PROMOTION   = 1 << 4,
    MOVE_DROP        = 1 << 5
};

typedef struct {
    uint8_t from;
    uint8_t to;
    uint8_t piece;     /* moving piece type (before promotion) */
    uint8_t captured;  /* captured piece type, or PIECE_NONE */
    uint8_t promotion; /* promoted piece type, or PIECE_NONE */
    uint8_t flags;
    uint8_t castleSide; /* 0 = kingside, 1 = queenside, for MOVE_CASTLE */
    uint8_t castleKing; /* king slot that castles, for multi-king variants */
    uint8_t castleRookFrom; /* castling rook origin, for 960 notation */
    int score;         /* search move-ordering score */
} Move;

typedef struct {
    /* Mailbox: color * PIECE_TYPE_COUNT + type, or SQUARE_EMPTY. */
    uint8_t squares[NUM_SQUARES];

    Bitboard pieces[2][PIECE_TYPE_COUNT];
    Bitboard occupancy[2];
    Bitboard all;

    uint64_t hash;
    uint8_t turn;      /* WHITE or BLACK */
    uint16_t castling; /* CASTLE_* bit mask, one bit per king/rook side */
    int16_t epSquare;   /* first en-passant target square, or SQ_NONE */
    int16_t epVictimSquare; /* pawn captured by en passant, or SQ_NONE */
    Bitboard epTargets; /* every square a multi-step pawn crossed */
    uint16_t halfmoves;
    uint16_t fullmoves;
    int16_t kingSquare[2][MAX_KINGS];

    /* Castling origins. Fixed variants fill these from CastlingRules;
     * Chess960 positions fill them from the actual king/rook files. */
    int16_t castlingKingHome[2][MAX_KINGS];
    int16_t castlingRookHome[2][MAX_KINGS][2];

    /* Three-check counters. */
    uint8_t checkCount[2];

    /* Falcon-Hunter reserve state: [color][0 = falcon, 1 = hunter]. */
    uint8_t fairyInHand[2][2];
    uint8_t lostMajors[2];

    /* Musketeer reserve state: [color][slot].
     * `musketeerGate` is the file (0..7) whose back-rank piece is the gate
     * helper, or SQ_NONE when the piece has gated or been lost. */
    uint8_t musketeerType[2][2];
    int8_t musketeerGate[2][2];
} Board;

enum GameResult {
    GAME_ON = 0,
    WHITE_WIN,
    BLACK_WIN,
    GAME_DRAW
};

static inline int pieceCode(int color, int type) {
    return color * PIECE_TYPE_COUNT + type;
}

static inline int pieceCodeColor(int code) {
    return code / PIECE_TYPE_COUNT;
}

static inline int pieceCodeType(int code) {
    return code % PIECE_TYPE_COUNT;
}

static inline int opponent(int color) {
    return color ^ 1;
}

#endif
