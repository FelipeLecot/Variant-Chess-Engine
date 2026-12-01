# Changelog

All notable changes to this project are recorded here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses semantic
versioning.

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
