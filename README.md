# Variant Chess Engine

One engine core, one binary per chess variant. Written in C11, following the same
lineage as [`Chess-Engine`](../Chess-Engine) and [`Hex-Chess-Engine`](../Hex-Chess-Engine):
bitboards, generated attack tables, alpha-beta search, a Zobrist-keyed transposition
table, and the UCI protocol.

The difference is that the board shape and the pieces are **data**, not code. A variant
is one file that declares its geometry, piece table, pawn rules, and castling rules. The
engine core never branches on the variant name.

## Variants

| `VARIANT` | Board | Pieces | Rules |
| --- | --- | --- | --- |
| `six` | 6x6 (36 cells) | no bishops | pawn double-step, en passant, promotion to Q/R/N, checkmate/stalemate, no castling |
| `shako` | 10x10 (100 cells) | cannon, elephant | full Shako: pawn double-step, en passant, six promotion choices, castling |

`six` is a flat 6x6 board. Both variants are flat 2D boards, matching the Cursed Chess
platform's board model.

## Build

```sh
make all                 # UCI + HTTP server binaries for both variants
make VARIANT=shako       # only the shako pair
make VARIANT=six         # only the six pair
make server VARIANT=six  # only the HTTP server
make wasm-all            # dist/wasm/engine-six.js + engine-shako.js
```

Requirements: a C11 compiler and `make`. WASM needs Docker with the Emscripten
image (pulled on first use). No third-party runtime dependencies.

## Run

UCI, from any GUI or test harness:

```sh
./bin/engine-shako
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
./bin/engine-shako perft 3 "c8c/ernbqknbre/pppppppppp/10/10/10/10/PPPPPPPPPP/ERNBQKBNRE/C8C w KQkq - 0 1"
./bin/engine-shako divide 3
./bin/engine-six bench
```

`bench` runs perft 1-4 and a depth-5 search. It is the quick smoke test for CI and for a
new build on a new machine.

## JSON service

The native service speaks the same JSON contract as the Cursed Chess engine. See
[`docs/JSON-CONTRACT.md`](docs/JSON-CONTRACT.md).

```sh
make server VARIANT=shako
APP_HOST=0.0.0.0 APP_PORT=4000 ./bin/engine-shako-server
```

```
GET  /health
GET  /ready
POST /legal-moves
POST /analyze
POST /apply-move
```

The server is thread-per-connection, but engine-exclusive routes are serialized
because the search keeps process-global attack tables and a transposition table.

## WASM

```sh
make wasm-all
```

Output:

```
dist/wasm/engine-six.js
dist/wasm/engine-shako.js
```

Each file is a self-contained ES module (`SINGLE_FILE=1`) exporting the factory
`createVariantEngineModule`. The exported functions are `wasm_init`,
`wasm_legal_moves`, `wasm_analyze`, `wasm_apply_move`, and `wasm_free_string`.

## Test

```sh
make all-tests
```

The Unity suite covers bitboards, FEN round-trips, incremental Zobrist hashes, UCI
notation round-trips, promotion choices, cannon screens, elephant jumps, castling, en
passant, mate/stalemate, a color-mirror perft invariant, and exact perft regression
values.

## Perft

| Variant | d1 | d2 | d3 | d4 | d5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| `six` | 16 | 244 | 4,070 | 63,468 | 1,078,273 |
| `shako` | 58 | 3,422 | 189,146 | 10,529,830 | - |

Depth 1 was verified by hand for both start positions. Deeper values are regression
values produced by this engine, and the mirror test checks that reversing colors and
ranks preserves perft.

## How it works

The short version:

- **Bitboard width is derived from the board size.** `Bitboard` is an array of
  `BB_WORDS` 64-bit words, so 36 cells use one word and 100 cells use two. The hex
  engine's 128-bit `lo`/`hi` split is the same idea, generalized.
- **Geometry is generated, not hand-written.** Every variant declares direction deltas.
  `initGeometry()` walks each direction from every square, records the ray, and fills a
  blocker-pattern table. This is the hex engine's per-ray magic trick applied to any
  rectangular board.
- **Movement is a small set of kinds:** leaper, rider, cannon, pawn, king. A piece
  chooses a leap group and a direction mask; it does not own code.
- **Legality is make-and-test.** Pseudo-legal moves are filtered by applying the move and
  asking whether the mover's king is attacked.
- **Zobrist keys are deterministic.** A fixed-seed xorshift generator produces the same
  keys on every run, which makes hash bugs reproducible.
- **Positional scores are generated.** Piece-square values come from center proximity and
  relative rank, so they work on 6x6 and 10x10 without a hand-written table per size.

See [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) for the details, and
[`docs/ADDING_A_VARIANT.md`](docs/ADDING_A_VARIANT.md) for the extension procedure.

## Engine limits

This is a deliberate v0.1 baseline, not a peak-strength engine:

- single-threaded search, no pondering, no opening book, no endgame tablebases
- `go infinite` is capped at depth 8 because the UCI loop is synchronous
- evaluation is material + generated piece-square scores; no mobility, pawn structure, or
  king-safety tuning yet
- insufficient-material detection is conservative (K vs K, K + one minor vs K)

## Versioning and releases

`VERSION` is the single source of truth. The Makefile injects it into the binary, and
`--version` prints it together with the variant and board size:

```sh
$ ./bin/engine-shako --version
Variant Chess Engine 0.2.0 variant=shako board=10x10
```

Create a release the same way as the other engines: bump `VERSION`, update
`CHANGELOG.md`, build, tag, and push the tag.

```sh
make release             # builds both, writes dist/*.tar.gz
git tag v0.1.0
git push origin v0.1.0
```

Platforms should pin a tag, never a branch. The tarball name carries both the variant and
the version, so a pin is unambiguous:

```
dist/variant-chess-engine-six-0.2.0.tar.gz
dist/variant-chess-engine-shako-0.2.0.tar.gz
```

## Roadmap

- more flat variants: larger boards and new fairy pieces (archbishop, chancellor, camel,
  zebra, grasshopper)
- per-variant evaluation tuning and an opening book
- Cursed Chess integration for the `six` and `shako` modes

## License

GPL-3.0-only. See [`LICENSE`](LICENSE) and [`NOTICE`](NOTICE).

The vendored cJSON library keeps its own MIT license in
[`vendor/cjson/LICENSE`](vendor/cjson/LICENSE).
