# Variant Chess Engine

One engine core, one binary per chess variant. Written in C11, following the same
lineage as [`Chess-Engine`](../Chess-Engine) and [`Hex-Chess-Engine`](../Hex-Chess-Engine):
bitboards, generated attack tables, alpha-beta search, a Zobrist-keyed transposition
table, and the UCI protocol.

The difference is that the board shape and the pieces are **data**, not code. A variant
is one file that declares its geometry, piece table, pawn rules, and castling rules. The
engine core never branches on the variant name, and a new mode does not fork move
generation, search, or evaluation.

## Variants

| `VARIANT` | Board | Pieces | Rules |
| --- | --- | --- | --- |
| `six` | 6x6 | no bishops | Los Alamos: no double-step, no en passant, no castling |
| `shako` | 10x10 | cannon, elephant | full Shako, six promotion choices, castling |
| `horde` | 8x8 | standard army + 36 white pawns | White has no king; Black wins by taking every pawn |
| `doublechess` | 16x12 | two complete armies | two kings per side; mate either one; up-to-four pawn step; per-half castling |
| `musketeer` | 8x8 | standard army + 2 chosen fairy pieces | 10-piece selection, gating, promotion to chosen pieces |
| `berolina` | 8x8 | Berolina pawns | diagonal push, straight capture, en passant |
| `falconhunter` | 8x8 | falcon, hunter | reserve entry after a major piece is lost |
| `chess960` | 8x8 | standard army | random back rank, 960 castling |
| `reallybadchess` | 8x8 | random back ranks | random armies, normal chess rules |
| `kingofthehill` | 8x8 | standard army | reach d4/e4/d5/e5 to win |
| `threecheck` | 8x8 | standard army | give three checks to win |
| `all` | 8x8 | every supported piece | fixed showcase position and arbitrary mixed boards |
| `grasshopper` | 8x8 | grasshopper | knights replaced by grasshoppers |
| `chancellor` | 8x8 | chancellor | queen replaced by rook + knight |
| `archbishop` | 8x8 | archbishop | queen replaced by bishop + knight |
| `amazon` | 8x8 | amazon | queen replaced by queen + knight |
| `nightrider` | 8x8 | nightrider | knights replaced by nightriders |
| `camel` | 8x8 | camel | knights replaced by camels |
| `zebra` | 8x8 | zebra | knights replaced by zebras |
| `cannon` | 8x8 | cannon | rooks replaced by cannons |

The extended FEN letters and per-variant rules are documented in
[`docs/VARIANTS.md`](docs/VARIANTS.md).

## Build

```sh
make all                 # UCI + HTTP server binaries for every variant
make VARIANT=shako       # only the shako pair
make VARIANT=horde       # only the horde pair
make server VARIANT=all  # only the HTTP server
make wasm-all            # dist/wasm/engine-<variant>.js
```

Requirements: a C11 compiler and `make`. WASM needs Docker with the Emscripten
image (pulled on first use). No third-party runtime dependencies.

## Run

UCI, from any GUI or test harness:

```sh
./bin/engine-shako
./bin/engine-horde
./bin/engine-all
```

```
uci
isready
position startpos moves a3a5
go depth 6
quit
```

Convenience commands outside UCI:

```sh
./bin/engine-six --version
./bin/engine-six perft 4
./bin/engine-shako perft 3 "c8c/ernbqkbnre/pppppppppp/10/10/10/10/PPPPPPPPPP/ERNBQKBNRE/C8C w KQkq - 0 1"
./bin/engine-horde perft 2
./bin/engine-all divide 2
./bin/engine-all bench
```

`bench` runs perft 1-4 and a search at the variant default depth. It is the quick smoke test for CI and for a
new build on a new machine.

## JSON service

The native service speaks the same JSON contract as the Cursed Chess engine. See
[`docs/JSON-CONTRACT.md`](docs/JSON-CONTRACT.md).

```sh
make server VARIANT=all
APP_HOST=0.0.0.0 APP_PORT=4000 ./bin/engine-all-server
```

```
GET  /health
GET  /ready
POST /start
POST /legal-moves
POST /analyze
POST /stop
POST /apply-move
```

The server is thread-per-connection, but engine-exclusive routes are serialized
because the search keeps process-global attack tables and a transposition table.

Empty or missing `position` uses the variant start position. `chess960` and
`reallybadchess` generate a fresh start, so a caller that needs a reproducible game
should store the returned FEN and send it back on later requests.

## WASM

```sh
make wasm-all
```

Output:

```
dist/wasm/engine-six.js
dist/wasm/engine-shako.js
dist/wasm/engine-all.js
...
```

Each file is a self-contained ES module (`SINGLE_FILE=1`) exporting the factory
`createVariantEngineModule`. The exported functions are `wasm_init`, `wasm_start`,
`wasm_legal_moves`, `wasm_analyze`, `wasm_apply_move`, and `wasm_free_string`.

## Test

```sh
make all-tests
```

Every variant runs the same Unity suite: bitboards, FEN round-trips, incremental
Zobrist hashes, UCI notation round-trips, promotion choices, perft, JSON operations,
and rule-specific tests. The 8x8 modes add tests for compound pieces, directional
falcon/hunter movement, grasshopper jumps, nightriders, Berolina pawns,
Chess960 castling, Falcon-Hunter entry, kingless elimination, King of the Hill and
three-check results.

## Tools

`make tools VARIANT=<mode>` builds every measurement tool for one variant. They
are not part of the engine binaries.

| Tool | What it measures |
| --- | --- |
| `perftsuite` | perft from middlegame positions reached by random play, for regression |
| `raybench` | slider lookup: v0.6 pattern table, per-ray magic, per-square magic, bit scan |
| `magicgen` | prints the `src/ray_magics.h` block for the selected board shape |
| `match` | engine-vs-engine games with an in-process referee (A/B or imbalance) |
| `pieceval` | mobility model and generated piece-square tables of every piece |
| `treedump` | the alpha-beta tree of one search, as JSON lines (`-DSEARCH_TRACE`) |
| `texelfeat` / `texelfit` | features and fit for Texel tuning of piece values |
| `branching` | nodes per depth and the effective branching factor |

Python helpers in `tools/`: `matches.py` (parallel match driver), `piecevalues.py`
(self-play measurement and mobility model), `texel.py` (reference fitter),
`treefig.py` and `pstfig.py` (figures).

```sh
make tools VARIANT=all
./bin/raybench-all 4000000 0.35
python3 tools/matches.py ab --variant shako --a bin/engine-shako --b /tmp/old/bin/engine-shako
python3 tools/piecevalues.py run --pairs 200 --depth 4 --only all
python3 tools/piecevalues.py mobility
```

## Perft

| Variant | d1 | d2 | d3 | d4 |
| --- | ---: | ---: | ---: | ---: |
| `six` | 10 | 100 | 1,212 | 14,332 |
| `shako` | 58 | 3,364 | 185,938 | 10,273,158 |
| `horde` | 8 | 128 | - | - |
| `doublechess` | 72 | 5,184 | 389,450 | - |
| `musketeer` | 20 | 400 | 8,862 | - |
| `berolina` | 30 | - | - | - |
| `falconhunter` | 20 | - | - | - |
| `kingofthehill` | 20 | - | - | - |
| `threecheck` | 20 | - | - | - |
| `all` | 29 | - | - | - |

Depth 1 was verified by hand for the fixed starts. Deeper values are regression values
produced by this engine.

## How it works

The short version:

- **Bitboard width is derived from the board size.** `Bitboard` is an array of
  `BB_WORDS` 64-bit words, so 36 cells use one word and 100 cells use two.
- **Geometry is generated, not hand-written.** Every variant declares direction deltas.
  `initGeometry()` walks each direction from every square, records the ray, and indexes
  its attack table with a per-ray magic multiply. One magic per 64-bit word makes the
  index work on boards of any width.
- **Movement is a small set of kinds:** leaper, rider, cannon, pawn, king, directional
  rider, grasshopper, nightrider, and Berolina pawn. A piece may combine several
  components; a chancellor is a rook rider plus a knight leap, for example.
- **Legality is make-and-test.** Pseudo-legal moves are filtered by applying the move and
  asking whether any of the mover's kings is attacked. The attack test intersects the
  possible attackers with the pieces on the squares that can attack the target on an
  empty board (reverse tables, built from the piece data). Kingless Horde sides skip the
  test and use the elimination result instead.
- **Zobrist keys are deterministic.** A fixed-seed xorshift generator produces the same
  keys on every run, which makes hash bugs reproducible.
- **Positional scores are generated from mobility.** Each piece-square score is its
  expected number of moves from that square, minus the board average, times 8 cp. The
  same rule gives a knight its centre bonus, a rook a small one, and every fairy piece a
  table, including per-colour tables for directional pieces.
- **Piece values are measured.** Self-play imbalance matches turn an Elo result into a
  pawn difference (`tools/piecevalues.py`); Texel tuning and a mobility model are kept
  as cross-checks. See `docs/data/`.
- **Start positions are data.** Fixed variants use a FEN. Chess960 generates a legal
  random back rank and Shredder castling letters. Really Bad Chess generates random
  back ranks from a piece pool.

See [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) for the details and
[`docs/ADDING_A_VARIANT.md`](docs/ADDING_A_VARIANT.md) for the extension procedure.

## Cursed Chess site integration

This repository publishes the engine binaries; it does not deploy the website.
`cursedchess.com` is built from the separate `cursed-chess` repository. A new
mode appears there only after:

1. this repository is released and tagged;
2. `cursed-chess/apps/engines/variant` is bumped to that tag;
3. the site's API variant enum/router and start FENs include the mode;
4. the web variant switch, square-board parser, piece artwork and routes include it;
5. puzzle pools are seeded for the mode;
6. the engine service is added to compose/ECR/Helm and deployed.

Until those steps happen, a mode is available from `bin/engine-<variant>` and
from this repository's WASM/JSON artifacts, but not from the live site.

## Engine limits

- single-threaded search, no pondering, no opening book, no endgame tablebases
- `go infinite` is capped at depth 8 because the UCI loop is synchronous
- evaluation is material + mobility-based piece-square scores, plus fixed pawn-structure,
  king-shield and development terms; there is no passed-pawn or king-attack term
- values are measured at depth-4 self-play (depth 3 on 9x9 and larger), so they carry
  that search horizon
- insufficient-material detection is conservative (K vs K, K + one minor vs K)

## Versioning and releases

`VERSION` is the single source of truth. The Makefile injects it into the binary, and
`--version` prints it together with the variant and board size:

```sh
$ ./bin/engine-shako --version
Variant Chess Engine 0.3.0 variant=shako board=10x10
```

Create a release the same way as the other engines: bump `VERSION`, update
`CHANGELOG.md`, build, tag, and push the tag. After adding a board shape or a new
direction set, regenerate the ray magics with `scripts/gen-ray-magics.sh` first.

```sh
make release
git tag v0.5.0
git push origin v0.5.0
```

Platforms should pin a tag, never a branch. The tarball name carries both the variant and
the version, so a pin is unambiguous.

## Roadmap

- per-variant evaluation tuning and an opening book
- more flat variants and additional fairy pieces
- Cursed Chess integration for every flat-board mode

## License

GPL-3.0-only. See [`LICENSE`](LICENSE) and [`NOTICE`](NOTICE).

The vendored cJSON library keeps its own MIT license in
[`vendor/cjson/LICENSE`](vendor/cjson/LICENSE).
