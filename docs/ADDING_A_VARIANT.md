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

Values are centipawns. They feed evaluation and move ordering (MVV-LVA) only; move
generation does not read them.

A new piece needs a value before it can be played well. There is no default that
fits a fairy piece, so measure it:

1. `tools/pieceval.c` prints the mobility model: mean moves on an empty board,
   expected moves at 35% occupancy, and the generated piece-square table. A piece
   whose mobility is close to a knight's starts near 320.
2. `tools/piecevalues.py` measures it by self-play. Add one experiment: a start
   position with the piece on a square of a piece of known value, plus the
   calibration runs (`pawn +1`, `pawn +2`). The result is a value in pawns,
   converted with that build's Elo-per-pawn slope. Compare a weak piece against a
   pawn, not against a knight: the Elo-to-pawn conversion is only linear for small
   imbalances.
3. `tools/texelfeat.c` + `tools/texelfit.c` fit the values of all pieces to the
   results of those games as a cross-check.

The piece-square table needs no work: it is generated from the mobility model, and
a directional piece gets a table per colour automatically.

## 7. Pawn rules

```c
.pawns = {
    .doubleStep = true,
    .enPassant = true,
    .maxInitialStep = 2,            /* 1..4; 0 falls back to doubleStep ? 2 : 1 */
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
for variants that do not use them. A multi-step push records every crossed square in
`Board.epTargets`, so en passant works on each one.

## 8. Castling rules

Set `.enabled = false` to disable castling. Otherwise:

```c
.castling = {
    .enabled = true,
    .kingCount = { 1, 1 },              /* royal kings per side, up to MAX_KINGS */
    .kingHome = {
        { SQ(5, 1), SQ_NONE },          /* white king slots */
        { SQ(5, 8), SQ_NONE }           /* black king slots */
    },
    .rookHome = {
        { { SQ(8, 1), SQ(1, 1) }, { SQ_NONE, SQ_NONE } },  /* white */
        { { SQ(8, 8), SQ(1, 8) }, { SQ_NONE, SQ_NONE } }   /* black */
    },
    .rightBit = {
        { { CASTLE_WK, CASTLE_WQ }, { 0, 0 } },
        { { CASTLE_BK, CASTLE_BQ }, { 0, 0 } }
    }
}
```

`SQ(file, rank)` is a local macro in the variant file. The rook must be at least three
files away from the king; the generation code rejects a two-file castle because the king
would land on the rook. `rightBit` is a 16-bit mask: one bit per king and side. The
standard `CASTLE_WK/WQ/BK/BQ` bits cover king slot 0; a second king uses bits 16-128.
`doublechess` is the reference for two kings and four rooks per side.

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

## 8x8 variants and extended pieces

8x8 variants include [`src/variants/common8.h`](../src/variants/common8.h), which
provides the shared direction table, leap groups, ray group, standard pawn rules,
Berolina pawn rules, castling macros, and piece-entry macros. A variant file is still
one `const VariantDef` plus a build entry.

### Multiple movement components

`PieceSpec` has a primary movement plus optional extra components:

```c
[PIECE_CHANCELLOR] = {
    .name = "chancellor", .present = true, .letter = 'L', .value = 850,
    .movement = MOVEMENT_RIDER, .rayGroup = 0, .rayMask = 0x000F,
    .extraMoveCount = 1,
    .extraMoves = {
        { .movement = MOVEMENT_LEAPER, .leapGroup = C8_LEAP_KNIGHT }
    }
}
```

Movement kinds: `LEAPER`, `RIDER`, `CANNON`, `PAWN`, `KING`, `DIRECTIONAL_RIDER`,
`GRASSHOPPER`, `NIGHTRIDER`, `BEROLINA_PAWN`.

`DIRECTIONAL_RIDER` uses per-color masks, for example falcon:

```c
.forwardMask = { 0x0030, 0x00C0 },
.backwardMask = { 0x0002, 0x0001 }
```

### Pawn rules

`PawnRules` now supports multiple pushes and captures:

```c
.doubleStep = true,
.enPassant = true,
.noDoubleStepMask = 0,       /* bit color: suppress that side's multi-step */
.maxInitialStep = 2,         /* Double Chess uses 4 */
.pushCount = { 2, 2 },
.pushDir = { { 4, 5 }, { 6, 7 } },
.captureCount = { 1, 1 },
.captureDir = { { 0 }, { 1 } },
```

`VariantDef.berolinaPawns` holds the rules used by `MOVEMENT_BEROLINA_PAWN`.

### Variant rules

`VariantDef.rules` declares variant behavior:

```c
.rules = {
    .kingless = { true, false },
    .winCondition = WIN_ELIMINATION,
    .eliminationWinner = BLACK,
    .falconHunter = false,
    .threeCheck = false,
    .defaultDepth = 4,
    .startMode = START_FIXED
}
```

`START_CHESS960` and `START_RANDOM_ARMY` generate the start position at runtime.
`START_RANDOM_ARMY` uses `.randomPool` / `.randomPoolCount`.

### Castling

`CASTLE_STYLE_CLASSIC` keeps the king-two-squares rule used by Shako and standard
8x8. `CASTLE_STYLE_CHESS960` uses g/c king destinations and f/d rook destinations,
with origins stored on the `Board`.

### Checks for a new mode

- Add the `VARIANT_<NAME>` branch to `config.h` with the board size.
- Add the name to `VARIANTS` in the Makefile.
- Add a `src/variants/<name>/variant.c` with `const VariantDef VARIANT`.
- Add the mode to the README variant table.
- Add a variant-specific test or extend `src/test.c` with a conditional test.
- Run `make build VARIANT=<name>`, `make test VARIANT=<name>`, and
  `make all-tests`.
- For a release, bump `VERSION`, update `CHANGELOG.md`, tag, and push.
