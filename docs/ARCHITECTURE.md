# Architecture

## Goal

Support many chess variants with one engine core, without `#ifdef` forks of move
generation, search, or evaluation. A variant supplies geometry and rules as tables. The
core reads the tables.

The compile-time model is one binary per variant, the same model the other engine repos
use. The runtime model is still no-variant-branches: `VARIANT` is a
`const VariantDef`, and every module reads it.

```
main.c / uci.c
     |
  search.c  <->  evaluation.c
     |                |
  movegen.c          tt.c
     |                |
  board.c  <->  geometry.c
     |                |
  bitboard.c      variant.c   (one per build)
     |
  config.h
```

## 1. Board and bitboards

`config.h` derives three constants from `VARIANT`:

```c
#define BOARD_FILES 6
#define BOARD_RANKS 6
#define NUM_SQUARES (BOARD_FILES * BOARD_RANKS)
#define BB_WORDS    ((NUM_SQUARES + 63) / 64)
```

`Bitboard` is `uint64_t words[BB_WORDS]`. For 36 cells that is one word; for 100 cells
that is two. All operations loop over `BB_WORDS`, which the compiler unrolls because the
count is a constant.

The unused high bits of the last word are masked in `bbNot()` and never set elsewhere.
`BB_ALL` is the only "all cells" mask.

`Board.squares[]` is a byte mailbox. A cell holds
`color * PIECE_TYPE_COUNT + type`, or `SQUARE_EMPTY`. That is 0..15 for a piece, so a
piece code fits in one byte. The bitboards are a derived index over the same data.

`Board` also carries the Zobrist hash, side to move, castling mask, en-passant target,
clocks, and the two king squares. The king squares are maintained incrementally by the
same helpers that update the pieces.

## 2. Geometry: the generalized hex trick

The hex engine could not use per-square magic bitboards because the center square had 24
relevant blocker bits, and a per-square table would have needed 256 MB. Its solution was
per-ray tables: each ray has at most 9 relevant blockers, so a table of 512 entries per
(square, direction) is enough. This engine generalizes that solution.

A variant declares a direction table:

```c
static const int8_t DIRECTIONS[8][2] = {
    { 0,  1}, /* N  */
    { 0, -1}, /* S  */
    { 1,  0}, /* E  */
    {-1,  0}, /* W  */
    { 1,  1}, /* NE */
    {-1,  1}, /* NW */
    { 1, -1}, /* SE */
    {-1, -1}  /* SW */
};
```

It also declares one or more **ray groups**. A ray group is a list of direction indices.
A piece selects a subset with `rayMask`:

- rook: directions 0-3
- bishop: directions 4-7
- queen: all 8
- cannon: directions 0-3

`initGeometry()` then builds, for every ray group and every square:

1. a `Ray`: the ordered list of cells reached by stepping the delta until
   `fileRankSquare()` returns `SQ_NONE`
2. an attack table indexed by a blocker pattern

The pattern excludes the ray's endpoint, because the endpoint is attacked whether or not
it is occupied. A ray of length L therefore needs `2^(L-1)` entries. On 6x6 the longest
ray is 5, so 16 entries; on 10x10 the longest is 9, so 256 entries.

```c
#define MAX_RAY_LEN          ((BOARD_FILES > BOARD_RANKS) ? BOARD_FILES : BOARD_RANKS)
#define MAX_RAY_PATTERN_BITS (MAX_RAY_LEN - 2)
#define MAX_RAY_PATTERNS     (1u << MAX_RAY_PATTERN_BITS)
```

The tables are heap-allocated per group, so a variant that uses two ray groups pays for
two, not eight.

`stepSquare()` is the only rectangular-specific function. A future non-rectangular
geometry replaces it (or the builder that calls it) and keeps the `Ray` table contract
unchanged.

### Leapers

Leap groups are lists of `(file delta, rank delta)` pairs. `initGeometry()` fills a
`Bitboard` per `(group, square)` by applying every delta and discarding off-board
targets. Knight, king, and elephant all use leap groups.

### Cannons

A cannon is not a rider with a flag. Its attack mask is:

- every empty square before the first blocker (quiet moves)
- the first occupied square after exactly one blocker (a capture target)

`cannonAttacks()` walks the same `Ray` lists and computes this on the fly. It is O(ray
length), which is at most 9 on a 10x10 board, and it avoids a second multi-megabyte
table whose semantics differ from a rider's.

`attacksBy()` includes cannon capture targets, so a king is correctly considered in check
when a cannon has exactly one screen between it and the king.

## 3. Pieces as data

Every `PieceSpec` says:

```c
typedef struct {
    const char *name;
    bool present;
    char letter;      /* FEN letter */
    int value;        /* centipawns */
    uint8_t movement; /* LEAPER / RIDER / CANNON / PAWN / KING */
    uint8_t leapGroup;
    uint8_t rayGroup;
    uint16_t rayMask;
} PieceSpec;
```

The `PieceType` enum is fixed for all variants:

```
PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING, CANNON, ELEPHANT
```

A variant marks the types it uses with `present = true`. The others simply have empty
bitboards. Adding a new piece means appending one enum value and one table entry; no
existing piece is renumbered.

## 4. Pawn rules

Pawns are the one piece whose movement depends on color and board orientation, so
`PawnRules` stores it explicitly:

```c
typedef struct {
    bool doubleStep;
    bool enPassant;
    int8_t pushDir[2];        /* direction index per color */
    int8_t captureDir[2][2];  /* two capture directions per color */
    int8_t startRank[2];
    int8_t promotionRank[2];
    int8_t promotionTypes[8];
    int promotionTypeCount;
} PawnRules;
```

`six` promotes to Q/R/N (no bishops). `shako` promotes to Q/R/C/B/N/E. A pawn move that
reaches the promotion rank expands into one `Move` per choice, so the search can compare
them.

## 5. Move generation and legality

`generatePseudoMoves()` walks the side-to-move's bitboards by piece type:

- pawns: push, double push, two capture directions, en passant, promotion expansion
- leapers: `leapGroup` target mask, filtered by friendly occupancy
- riders: `riderAttacks(group, sq, mask, all)`, filtered by friendly occupancy
- cannons: `cannonAttacks(...)`, filtered by friendly occupancy
- kings: king leap group

Castling is generated once, after the king, only in non-capture mode. It checks the
right bit, the king and rook home squares, an empty path, a minimum separation of three
files, and attacks on the king's start, transit, and destination squares.

`generateLegalMoves()` then filters the pseudo-legal list:

```c
Board after = board;
makeMove(&after, move);
return !inCheck(&after, moverColor);
```

This is simple and correct. It is also why perft on 10x10 is fast enough for regression
testing but not a speed champion. A later optimization can add pin-aware filtering.

## 6. Making moves

`makeMove()` is copy-friendly: the search copies the whole `Board` (about 420 bytes on
Shako) and mutates the copy. It updates:

- captured piece, including the pawn removed by en passant
- the moving piece, applying promotion
- the castling rook
- castling rights (king move, rook move, rook captured on its home square)
- en-passant target after a double push
- halfmove clock (reset on pawn move or capture)
- fullmove number
- side to move
- the Zobrist hash, incrementally

The hash is updated by xor-ing out the old side/castling/en-passant keys and xor-ing in
the new ones, plus per-piece keys from `addPieceRaw`/`removePieceRaw`.

The test suite checks every legal move from the start position: after `makeMove()`, the
incremental hash must equal `boardComputeHash()`, a full recomputation.

## 7. Zobrist keys

`initZobrist()` uses a fixed-seed xorshift PRNG:

```c
static uint64_t rngState = 0x9E3779B97F4A7C15ULL;
```

It generates `[color][type][square]`, side-to-move, 16 castling masks, and per-square
en-passant keys. Determinism is intentional: a failed hash comparison is reproducible
across runs and machines.

## 8. Evaluation

`initEvaluation()` fills a `[color][type][square]` table from two board-relative values:

- **center proximity**: `centerScore(file, rank)`, normalized to 0..100
- **relative rank**: distance advanced from the piece's own back rank

Each piece applies its own weights. For example:

- pawn: `relativeRank * 6 + center / 10`
- knight: `center * 15 / 100`
- king: a small back-rank safety bonus minus a center penalty
- rook: a "seventh rank" bonus when `relativeRank == BOARD_RANKS - 2`

`evaluateWhite()` adds material plus the table for white and subtracts both for black.
`evaluateSideToMove()` flips the sign for negamax and UCI.

The formula is size-independent, so Shako gets a coherent 10x10 table without a
hand-written array. Per-variant tuning can replace `positionalScore()` later without
changing the search.

## 9. Search

`searchPosition()` runs iterative deepening on a copy of the root board.

Each iteration is negamax with alpha-beta:

- transposition table probe (non-root only; root still uses the entry for move ordering)
- mate scores stored relative to the storing node, so mate distance survives a TT hit
- mate scores use the same root-relative ply in negamax and quiescence, so a mate in
  one always outscores a mate in two
- repetition draw if the current hash appeared on the search path four or more plies
  back, or twice in the game history supplied by the JSON layer
- fifty-move draw at `halfmoves >= 100`
- move ordering: TT move, promotions, MVV-LVA captures, killers, history
- PVS: first move full window, later moves null-window scout then re-search
- quiescence at the horizon: stand-pat plus captures; all evasions when in check
- time budget checked every 2048 nodes; the first iteration is never aborted, so a search
  with a tiny budget still returns a legal move

`SearchResult.completedDepth` is the depth that actually finished. A caller that needs a
trustworthy score must key on it, not on the requested depth.

## 10. Limits and next steps

- Repetition detection combines the search path with the optional `history` array from
  the JSON request. The platform keeps the authoritative history and sends its recent
  window (the last 128 positions); a third occurrence is a draw. UCI searches remain
  path-local because the protocol keeps the game history in the client.
- No aspiration windows, null-move pruning, late move reductions, or SEE yet.
- The TT is direct-mapped and fixed-size; `setoption name Hash value N` reallocates it.
- `go infinite` is capped because the UCI loop is synchronous.
- Evaluation has no mobility or pawn-structure terms.
