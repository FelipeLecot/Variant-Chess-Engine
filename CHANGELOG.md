# Changelog

All notable changes to this project are recorded here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses semantic
versioning.

## [0.7.4] - 2026-12-14

### Added

- UCI `stop` command: searches run in a background thread, `go infinite` runs until
  stopped, and `position`/`ucinewgame`/`quit` stop a running search first.
- `SearchLimits.stop` cancellation flag for embedders.

### Changed

- The HTTP/JSON service, `/stop` endpoint, Dockerfile, WASM bindings and their tests
  moved to `cursed-chess/apps/engines/variant`. This repository is now the C core
  and UCI front end only.

## [0.7.3] - 2026-12-07

### Fixed

- `berolina`: the development term read `VARIANT.pawns`, which is unset when a
  build has no ordinary pawns, so Black's whole army counted as undeveloped and
  the start position evaluated +24 for White. The term now uses the pawn rules
  the build actually has.

### Added

- A start-position symmetry test: every fixed start that is symmetric by design
  must evaluate to 0. It would have caught both the Shako FEN typo and the
  Berolina term.

## [0.7.2] - 2026-12-07

### Fixed

- `wildebeest`: Black pawns could not use the free advance. The own-half limit
  was compared as an upper bound for both colours, so Black's first extra step
  already looked out of bounds. Black now advances up to three squares like
  White, and both sides have 45 moves from the start position.

## [0.7.1] - 2026-12-07

### Fixed

- `shako`: the start position had Black's kingside bishop and knight swapped
  (rank 9 was `ernbqknbre` instead of `ernbqkbnre`), so Black's army was not the
  mirror of White's and the initial evaluation favoured White by 2 cp. Perft
  from the start position is now 58 / 3,364 / 185,938 / 10,273,158.

## [0.7.0] - 2026-12-07

### Added

- Piece values measured by self-play for every piece that no standard value
  covers: chancellor, archbishop, amazon, falcon, hunter, nightrider, cannon,
  elephant, leopard, unicorn, hawk, fortress, spider, camel, zebra, wazir,
  ferz, commoner, grasshopper, bear, wildebeest, marshal, cardinal, wolf,
  fox, prime minister and the musketeer pieces. See `docs/data/`.
- Piece-square tables generated from each piece's expected mobility on the
  board, so every piece (and every directional piece per colour) gets a table
  with no new code. Pawns score cubed progress to promotion.
- Structure terms on top of the piece tables: doubled and isolated pawns, a king
  pawn shield, and a penalty for minor pieces still behind the pawn rank, so an
  opening pawn push is not always the best move. Cheskers skips the pawn terms.
- `setoption name Value_<letter> value <cp>` replaces a piece value for
  tuning.
- Search tracing (`-DSEARCH_TRACE`) and a tree dump, used to compare the tree
  under different evaluations (`tools/treedump.c`, `tools/treefig.py`).
- Tools: `perftsuite` (middlegame perft), `raybench` (attack lookup
  comparison), `magicgen` + `scripts/gen-ray-magics.sh` (per-ray magics),
  `match` + `tools/matches.py` (engine vs engine), `pieceval` and
  `tools/piecevalues.py` (value models and self-play measurement),
  `texelfeat` + `tools/texel.py` (Texel tuning), `branching`.

### Changed

- Slider attacks use per-ray magic bitboards instead of a blocker-pattern
  table packed one bit test at a time. Each 64-bit word gets its own
  multiplier and is shifted down to its lowest mask bit first. Tables are
  packed per ray, so 16x12 no longer needs a scan fallback. Cannons and
  grasshoppers reuse the rider lookup instead of walking their rays.
- `isSquareAttacked()` uses reverse attack tables instead of building the
  whole attack set of one side.
- The auxiliary Zobrist key hashes only the fields that the variant's rules
  read.

### Fixed

- The auxiliary Zobrist key now covers absorption masks, Crazyhouse promoted
  flags and Seirawan vacated gates, which change legal play. Before, the
  transposition table and the repetition test could mix positions that differ
  only in those fields. FEN parsing also set absorption masks after computing
  the hash.
- A royal piece that is not the king (the maharajah) no longer contributes
  20,000 cp to every evaluation.
- Retired showcase builds (`grasshopper`, `chancellor`, `archbishop`,
  `amazon`, `nightrider`, `camel`, `zebra`, `cannon`) promoted pawns to
  pieces the build does not declare, which produced undeclared piece types
  that `boardToFen()` wrote as an empty letter.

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
