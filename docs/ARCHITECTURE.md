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

## 2. Geometry: per-ray magic bitboards

The hex engine could not use per-square magic bitboards because the center square had 24
relevant blocker bits, and a per-square table would have needed 256 MB. Its solution was
per-ray tables. This engine keeps the per-ray layout and indexes each ray with a magic
multiply.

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

`initGeometry()` then builds, for every ray group, square and direction:

1. a `Ray`: the ordered list of cells reached by stepping the delta until
   `fileRankSquare()` returns `SQ_NONE`
2. a `RayMagic`: the blocker mask, one multiplier per 64-bit word, a shift, and an
   offset into one packed attack table

The mask excludes the ray's endpoint, because the endpoint is attacked whether or not it
is occupied. A ray of length L therefore has `2^(L-1)` blocker patterns and gets exactly
that many table entries. The index is

```c
uint64_t h = 0;
for (int w = 0; w < BB_WORDS; w++)
    h += ((occupancy.words[w] & m->mask.words[w]) >> m->down[w]) * m->magic[w];
return h >> m->shift;
```

`down` moves the lowest mask bit of each word to bit 0. Without it, a mask bit at
position 63 can only change bit 63 of the product, and two such bits in different words
(the file-p ray on 16x12 has one in word 0 and one in word 1) always collide.

| Board | Words | Per-ray table | Per-square rook/bishop table |
| --- | ---: | ---: | ---: |
| 6x6 | 1 | 9 KB | 36 KB |
| 8x8 | 1 | 45 KB | 0.8 MB |
| 10x10 | 2 | 0.4 MB | 37 MB |
| 11x10 | 2 | 0.6 MB | 80 MB |
| 16x12 | 3 | 21 MB | 24 GB |

Per-square magics are the classic 8x8 scheme. They are about 2.5x faster than per-ray
magics on 8x8, but do not fit the large boards. `tools/raybench.c` measures all four
lookups (v0.6 pattern table, per-ray magic, per-square magic, bit scan) on any board.

The magics are stored in `src/ray_magics.h`, one block per board shape. Run
`scripts/gen-ray-magics.sh` after adding a board shape or a direction: it builds
`tools/magicgen.c` for each shape against an empty header and writes the file. At
startup every stored magic is checked while its table is filled. A ray without a stored
magic, or with a wrong one, is searched with a fixed seed (Double Chess needs about 1.3 s
for that, the 8x8 boards a few milliseconds). The test suite asserts that no build
searches.

`stepSquare()` is the only rectangular-specific function. A future non-rectangular
geometry replaces it (or the builder that calls it) and keeps the `Ray` table contract
unchanged.

### Leapers

Leap groups are lists of `(file delta, rank delta)` pairs. `initGeometry()` fills a
`Bitboard` per `(group, square)` by applying every delta and discarding off-board
targets. Knight, king, and elephant all use leap groups.

### Cannons and grasshoppers

A cannon is not a rider with a flag. Its attack mask is:

- every empty square before the first blocker (quiet moves)
- the first occupied square after exactly one blocker (a capture target)

`cannonAttacks()` uses two rider lookups per direction. The first gives the quiet
squares and the screen (the only occupied square in the result). The second, from the
screen in the same direction, gives the target. A grasshopper uses the first lookup to
find its hurdle and lands on the first square of the hurdle's own ray.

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

`inCheck()` asks `isSquareAttacked()` for each royal piece. That function does not build
the attack set of the whole side. `initAttackTables()` stores, for every piece type,
colour and target square, the squares from which that piece attacks the target on an
empty board (the transpose of the forward attack sets). Blockers only remove attacks, so
a real attacker must stand on one of them:

```c
Bitboard candidates = bbAnd(pieces, ATTACKERS[color][type][sq]);
if (bbIsEmpty(candidates)) continue;
if (ATTACK_IS_EXACT[type]) return true;   /* leapers and pawns */
/* riders, cannons, hoppers: confirm with the real attack set */
```

This is the "super-piece" test of 8x8 engines, built from data. Directional pieces need no
special case, because the table is transposed per colour. A grasshopper attacks nothing
on an empty board, so its table uses its full lines instead. Absorption pieces carry
per-square capabilities and are tested one by one.

A later optimization can add pin-aware filtering.

## 6. Making moves

`makeMove()` is copy-friendly: the search copies the whole `Board` (1,560 bytes on Shako,
2,296 on Double Chess) and mutates the copy. It updates:

- captured piece, including the pawn removed by en passant
- the moving piece, applying promotion
- the castling rook
- castling rights (king move, rook move, rook captured on its home square)
- en-passant targets after a multi-step push
- halfmove clock (reset on pawn move or capture)
- fullmove number
- side to move
- the variant state: hands, reserves, gates, explosions, colour changes, absorbed masks
- the Zobrist hash, incrementally

The hash is updated by xor-ing out the old side/castling/en-passant keys and the
auxiliary state key, and xor-ing in the new ones, plus per-piece keys from
`addPieceRaw`/`removePieceRaw`.

## 7. Zobrist keys

`initZobrist()` uses a fixed-seed xorshift PRNG:

```c
static uint64_t rngState = 0x9E3779B97F4A7C15ULL;
```

It generates `[color][type][square]`, side-to-move, castling masks, and per-square
en-passant keys. Determinism is intentional: a failed hash comparison is reproducible
across runs and machines.

`zobStateKey()` hashes the state that is not piece placement. It reads only the fields
that the variant's rules use (`VARIANT.rules`), so a plain variant pays for the
en-passant victim and nothing else:

| Field | Hashed when |
| --- | --- |
| en-passant victim and crossed squares | a multi-step push just happened |
| check counters | `threeCheck` |
| reserves, lost majors (capped at 2) | `falconHunter`, `stratomic` |
| duck square | `duck` |
| hands and promoted flags | `crazyhouse` |
| captured-piece pool | `promotionPool` |
| in-hand pieces and vacated gates | `seirawan` |
| stored pieces and gates | `musketeer` |
| castling origins | Chess960-style castling |
| capability masks of occupied squares | `absorption` |

Every field that changes legal play must be hashed, or the transposition table and the
repetition test mix two different positions. Two tests guard this: random games must
keep the incremental hash equal to `boardComputeHash()` at every ply, and two positions
from those games must share a hash exactly when they share a FEN.

## 8. Evaluation

Evaluation is material plus a generated piece-square table:

```c
score = (royal ? 0 : pieceValue(type)) + PST[color][type][sq]
```

Royal pieces have no material value: a king is never traded, and a kingless
Horde position must not look 20,000 cp down. `pieceValue()` reads
`PieceSpec.value`, or an override set with `setoption name Value_<letter>`
(tools use it to compare value tables on one binary).

### Piece values

Values are measured, not guessed. `tools/piecevalues.py` plays self-play
imbalance matches: a start position with one White piece replaced by the piece
under test, two calibration runs with one and two extra Black pawns, and the
Elo-per-pawn slope of the build turns each result into a pawn difference. The
raw results are in `docs/data/piece-values.json`.

`tools/texelfeat.c` + `tools/texelfit.c` fit the same values to the results of
those games (Texel tuning), and `tools/pieceval.c` computes the mobility model
described below. The three estimates are compared in the article; the shipped
values come from the self-play matches, rounded to 5 cp. On the 17 pieces measured
all three ways on 8x8, self-play and Texel correlate at 0.985 (mean absolute
difference 74 cp), self-play and the mobility model at 0.966 (94 cp), and the model
and Texel at 0.959 (94 cp).

### Positional tables

`initEvaluation()` fills `[color][type][square]` from the piece's **expected
mobility**: the number of moves it has from that square when every other
square is occupied with probability `PST_DENSITY` (0.35), half by each side.
The score is

```
PST_CP_PER_MOVE * (expectedMobility(sq) - mean over the board)
```

with `PST_CP_PER_MOVE = 8`. A move is worth the same to every piece; the
piece's value does not scale its table. The formula reads only the
`PieceSpec` and the board shape, so:

- every piece gets a table, including the 23 that return 0 in v0.6
- a directional piece gets a different table per colour (the falcon attacks
  north-east and north-west for White, south-east and south-west for Black)
- a rook gains a little in the centre and a knight a lot, from the same rule
- board size changes the numbers: a knight's mean mobility is 4.3 moves on
  8x8 and 5.0 on 10x10

Expected mobility is computed analytically per component: riders sum the
probability that each square on the ray is reached and is a legal
destination; cannons add the quiet squares and the capture after the screen;
grasshoppers the hurdle-and-landing pairs; nightriders a geometric sum per
leap direction; leapers a constant. Components of the variants never share a
destination, so their expectations add.

Pawns score progress to promotion cubed (`PAWN_PROMOTION_BONUS = 100` at the
promotion rank) plus a small centre term, so a first step is worth 1 cp and
the last steps most of the value. Kings keep a back-rank score.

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
- The structure terms are fixed constants, not tuned per variant, and there is no passed
  pawn or king-attack term yet.
