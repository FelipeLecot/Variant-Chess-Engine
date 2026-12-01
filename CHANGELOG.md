# Changelog

All notable changes to this project are recorded here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses semantic
versioning.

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
