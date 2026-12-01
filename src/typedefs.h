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
    MOVE_PROMOTION   = 1 << 4
};

typedef struct {
    uint8_t from;
    uint8_t to;
    uint8_t piece;     /* moving piece type (before promotion) */
    uint8_t captured;  /* captured piece type, or PIECE_NONE */
    uint8_t promotion; /* promoted piece type, or PIECE_NONE */
    uint8_t flags;
    int score;         /* search move-ordering score */
} Move;

typedef struct {
    /* Mailbox: 0..15 = color * PIECE_TYPE_COUNT + type, SQUARE_EMPTY = empty. */
    uint8_t squares[NUM_SQUARES];

    Bitboard pieces[2][PIECE_TYPE_COUNT];
    Bitboard occupancy[2];
    Bitboard all;

    uint64_t hash;
    uint8_t turn;      /* WHITE or BLACK */
    uint8_t castling;  /* CASTLE_* bit mask */
    int8_t epSquare;   /* en-passant target square, or SQ_NONE */
    uint16_t halfmoves;
    uint16_t fullmoves;
    int8_t kingSquare[2];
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
