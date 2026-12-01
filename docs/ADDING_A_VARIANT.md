# Adding a variant

A variant is one C file plus a build entry. No core file changes.

## 1. Create the variant directory

```sh
mkdir -p src/variants/myvariant
```

Create `src/variants/myvariant/variant.c`. It must define exactly one symbol:

```c
const VariantDef VARIANT = { ... };
```

Include `"variant.h"` for the types.

## 2. Declare board size

The board size is selected by a `-DVARIANT_*` macro in `config.h`. Add a branch there:

```c
#elif defined(VARIANT_MYVARIANT)
#define VARIANT_ID   "myvariant"
#define BOARD_FILES  8
#define BOARD_RANKS  8
```

Then add the variant to the Makefile's `VARIANTS` list.

## 3. Declare directions

```c
static const int8_t DIRECTIONS[8][2] = {
    { 0,  1}, { 0, -1}, { 1,  0}, {-1,  0},
    { 1,  1}, {-1,  1}, { 1, -1}, {-1, -1}
};
```

A delta is `(file delta, rank delta)`. `stepSquare()` handles bounds. Keep the count and
the array in sync in `.directions`.

## 4. Declare leap groups

A leap group is a list of deltas that a piece can jump to. The core precomputes a
`Bitboard` per `(group, square)`.

```c
static const int8_t KNIGHT_DELTAS[8][2] = {
    { 1,  2}, { 2,  1}, { 2, -1}, { 1, -2},
    {-1, -2}, {-2, -1}, {-2,  1}, {-1,  2}
};

static const LeapGroupDef LEAP_GROUPS[2] = {
    { 8, KNIGHT_DELTAS },
    { 8, KING_DELTAS   }
};
```

A leaper piece refers to the group by index in `PieceSpec.leapGroup`.

## 5. Declare a ray group

One ray group can hold every sliding direction for the variant. Pieces select a subset
with `rayMask` (bit `i` = the `i`-th direction in the group).

```c
static const uint8_t RAY_DIRECTIONS[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };

static const RayGroupDef RAY_GROUPS[1] = {
    { 8, RAY_DIRECTIONS }
};
```

Masks for the usual pieces:

| Piece | Mask | Directions |
| --- | --- | --- |
| rook | `0x000F` | 0-3 |
| bishop | `0x00F0` | 4-7 |
| queen | `0x00FF` | all |
| cannon | `0x000F` | 0-3 |

If a variant needs a second ray group, add it and reference it with
`PieceSpec.rayGroup`.

## 6. Fill the piece table

`PIECE_TYPE_COUNT` is fixed. Mark only the types the variant uses:

```c
.pieces = {
    [PIECE_PAWN] = {
        .name = "pawn", .present = true, .letter = 'P', .value = 100,
        .movement = MOVEMENT_PAWN
    },
    [PIECE_ROOK] = {
        .name = "rook", .present = true, .letter = 'R', .value = 500,
        .movement = MOVEMENT_RIDER, .rayGroup = 0, .rayMask = 0x000F
    },
    ...
}
```

`letter` is the FEN letter, uppercase. Black is encoded as lowercase automatically.

Values are centipawns. They feed evaluation only; move generation does not use them.

## 7. Pawn rules

```c
.pawns = {
    .doubleStep = true,
    .enPassant = true,
    .pushDir = { 0, 1 },            /* white, black */
    .captureDir = { { 4, 5 }, { 6, 7 } },
    .startRank = { 1, 4 },
    .promotionRank = { 5, 0 },
    .promotionTypes = { PIECE_QUEEN, PIECE_ROOK, PIECE_KNIGHT },
    .promotionTypeCount = 3
}
```

`pushDir` and `captureDir` are indices into `VARIANT.directions`. `startRank` and
`promotionRank` are zero-based rank indices. Set `doubleStep` or `enPassant` to `false`
for variants that do not use them.

## 8. Castling rules

Set `.enabled = false` to disable castling. Otherwise:

```c
.castling = {
    .enabled = true,
    .kingHome = { SQ(5, 1), SQ(5, 8) },
    .rookHome = {
        { SQ(8, 1), SQ(1, 1) },  /* white kingside, queenside */
        { SQ(8, 8), SQ(1, 8) }   /* black kingside, queenside */
    },
    .rightBit = {
        { CASTLE_WK, CASTLE_WQ },
        { CASTLE_BK, CASTLE_BQ }
    }
}
```

`SQ(file, rank)` is a local macro in the variant file. The rook must be at least three
files away from the king; the generation code rejects a two-file castle because the king
would land on the rook.

## 9. Start position

Provide a FEN that round-trips through `boardToFen()`:

```c
.startFen = "... w KQkq - 0 1"
```

Add a test that asserts `boardToFen(boardStart()) == VARIANT.startFen`. That catches rank
order, color, and piece-letter mistakes immediately.

## 10. Build and test

```sh
make build VARIANT=myvariant
make test  VARIANT=myvariant
```

Add the variant to the `VARIANTS` list in the Makefile so `make all` and
`make all-tests` include it.

Add at least:

- FEN round-trip
- start-position legal move count, verified by hand
- a perft depth-1 exact value
- a mirror-perft check
- one test per new piece rule
- promotion choices
- castling, if enabled
- en passant, if enabled

## Non-rectangular boards

The current geometry builder assumes `fileRankSquare()` and `stepSquare()` on a
rectangular grid. A non-rectangular variant could keep all downstream code unchanged by
replacing the builder that produces `Ray`s and leap tables: the rest of the engine only
consumes `rayAt()`, `riderAttacks()`, `leaperAttacks()`, and `cannonAttacks()`.

The clean way to do that is to add a `geometryKind` to `VariantDef` and let
`initGeometry()` dispatch to a builder. The `Ray` struct, the attack tables, move
generation, search, and evaluation do not need to change.
