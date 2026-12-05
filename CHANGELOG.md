# Changelog

All notable changes to this project are recorded here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses semantic
versioning.

## [0.6.2] - 2026-12-04

### Fixed

- `embassy`: castling now uses the actual start squares (king e1/e8, rooks
  a1/j1 and a8/j8) and the documented Capablanca destinations (king h1/b1 and
  rook g1/c1; Black mirrors). The definition previously named f1/f8 and i1/i8,
  so castling was never generated from the start position.

## [0.6.1] - 2026-12-04

### Added

- Threefold-repetition draws in the JSON layer. `legal-moves`, `apply-move` and
  `analyze` accept an optional `history` array of earlier FENs; a third occurrence
  ends the game with `"drawReason": "threefold-repetition"` and scores 0 in search.
- `drawReason` on draw results (`threefold-repetition`, `fifty-move`,
  `insufficient-material`, `stalemate`).

### Fixed

- Quiescence now offsets mate scores by the root-relative ply. A mate in two no
  longer outscores a mate in one, which made King of the Hill games shuffle a
  queen instead of mating.

## [0.6.0] - 2026-12-04

### Added

- Eighteen documented variants: Embassy, Gothic, Janus, Grand, Modern, Bear,
  Wildebeest, Wolf, Maharajah, Seirawan, Atomic, Antichess, Crazyhouse, Duck,
  Andernach, Absorption, Stratomic and Cheskers.

## [0.5.0] - 2026-12-03

### Added

- `musketeer`: Musketeer Chess 1.0 with ten selectable fairy pieces. Two chosen
  pieces per side wait behind the back rank and gate in automatically when their
  gate helper first moves; a captured helper loses the stored piece.
- Leopard, Musketeer Cannon, Unicorn, Dragon, Elephant, Hawk, Fortress and Spider
  movement, plus promotion to either selected piece.
- `;m=` FEN extension for the four stored pieces and gate files.
- Range-limited riders (`PieceSpec.maxRange`) and the new leaper groups.

## [0.4.0] - 2026-12-03

### Added

- `doublechess`: Hayward Double Chess on 16x12 with two complete armies and two
  royal kings per side. Mate either king to win. Pawns may open one to four
  squares and can be taken en passant on any crossed square. Each king castles
  with the two rooks on its own half.
- Multi-king board state, per-king castling rights, multi-step en-passant targets
  (`;ep=...`), and 16x12 ray scanning for rays too long for the blocker table.
- `POST /start` / `wasm_start` returns a fixed or fresh random start position.

### Removed

- `dunsany` is no longer built or served. Horde remains the kingless pawn-army
  mode.

## [0.3.1] - 2026-12-02

### Changed

- `six` now follows Los Alamos chess: pawns move one square only, en passant is
  off, and castling stays off. Promotion is still queen, rook, or knight.
- Six start perft is now 10 / 100 / 1,212 / 14,332.

## [0.3.0] - 2026-12-02

### Added

- 17 new 8x8 variants: `horde`, `dunsany`, `berolina`, `falconhunter`,
  `chess960`, `reallybadchess`, `kingofthehill`, `threecheck`, `all`,
  `grasshopper`, `chancellor`, `archbishop`, `amazon`, `nightrider`, `camel`,
  `zebra`, and `cannon`.
- Generic fairy-piece support: Berolina pawns, falcon, hunter, chancellor,
  archbishop, amazon, grasshopper, nightrider, camel, zebra, wazir, ferz and
  commoner. Pieces can combine several movement components.
- Chess960 castling origins per position, Shredder-FEN castling letters and
  king-takes-rook move notation.
- Kingless Horde/Dunsany sides and elimination game results.
- King of the Hill and three-check game results.
- Falcon-Hunter reserve entries (`f@e1`, `h@e1`) and extended FEN state
  (`;fh=...;lm=...`).
- Random Chess960 and Really Bad Chess start positions.
- Per-variant default search depth.
- `common8.h` shared 8x8 geometry tables while every variant still owns one
  `variant.c` file.

### Changed

- `PawnRules` supports multiple push/capture directions and per-color
  double-step suppression.
- `PieceSpec` supports compound movement components and per-color directional
  ray masks.
- `Board` tracks en-passant victims, Chess960 castling homes, three-check
  counters and Falcon-Hunter reserves.
- `gameStatus()` is the variant-aware terminal check used by JSON and search.
- JSON `gameOver` can be `"win"` for elimination, King of the Hill and
  three-check finishes; the winner field identifies the side.
- JSON move notation accepts drops such as `f@e1`.
- UCI and JSON defaults use the variant profile's depth.

## [0.2.1] - 2026-12-01

### Changed

- License changed to GPL-3.0-only; README and NOTICE updated. Vendored cJSON stays
  MIT. No engine behavior change.

## [0.2.0] - 2026-12-01

### Added

- JSON-in/JSON-out engine operations (`legal-moves`, `apply-move`, `analyze`) in
  `src/engine_ops.c`, shared by the native HTTP server and the WASM build.
- Native HTTP service (`make server`) with `/health`, `/ready`, `/legal-moves`,
  `/analyze`, and `/apply-move`, matching the Cursed Chess engine contract.
- Emscripten WASM artifacts per variant via `make wasm` / `make wasm-all`, written
  to `dist/wasm/engine-<variant>.js` as ES modules.
- `Dockerfile` with a `VARIANT` build arg.
- JSON contract documentation in `docs/JSON-CONTRACT.md`.

### Changed

- `engineInit()` is idempotent, so both the UCI binary and the JSON service can
  call it safely from multiple entry points.
- `make all` now builds the UCI binary and the HTTP server for each variant.
- Release tarballs include both binaries.

## [0.1.0] - 2026-12-01

### Added

- Generic C11 engine core: variable-width bitboards, generated ray/leap tables, a
  deterministic Zobrist hash, and a data-driven `VariantDef`.
- `six` variant: 6x6 board, no bishops, pawn double-step, en passant, promotion to
  queen/rook/knight, checkmate and stalemate. Castling disabled.
- `shako` variant: 10x10 Shako with cannons, elephants, six promotion choices, and
  castling on the f/b/i files.
- Alpha-beta search with iterative deepening, PVS, a transposition table, killers,
  history, quiescence search, repetition detection, and a time budget.
- UCI front end: `uci`, `isready`, `ucinewgame`, `position`, `go`, `setoption`,
  `perft`, `fen`, `d`, `eval`, `quit`.
- `perft`, `divide`, `bench`, and `--version` command-line modes.
- Unity test suite for both variants, including a color-mirror perft invariant.
- Release packaging via `make release` and tag-based versioning through `VERSION`.
