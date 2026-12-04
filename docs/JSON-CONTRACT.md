# JSON engine contract

The native server (`make server`) and the WASM build expose the same JSON-in /
JSON-out operations from `src/engine_ops.c`. One implementation, two transports.

All fields are camelCase. HTTP rejections stay `200`; the body carries an `error`
field. The variant is fixed per binary (`VARIANT=six`, `VARIANT=horde`, `VARIANT=all`, ...).

## Position string

A variant FEN, as described in [`VARIANTS.md`](VARIANTS.md):

```
<placement> <side> <castling> <en-passant> <halfmoves> <fullmoves>
```

Examples:

```
rnqknr/pppppp/6/6/PPPPPP/RNQKNR w - - 0 1
c8c/ernbqknbre/pppppppppp/10/10/10/10/PPPPPPPPPP/ERNBQKBNRE/C8C w KQkq - 0 1
rnbqkalz/pppppppp/fhgimjwx/2doce2/2DOCE2/FHGIMJWX/PPPPPPPP/RNBQKALZ w - - 0 1
```

An empty or missing `position` falls back to the variant start. `chess960` and
`reallybadchess` generate a fresh start position each time, so callers that need a
reproducible game must store the returned FEN and send it on later requests.

Variant state can be appended as a seventh token:

```
;checks=20          three-check counters
;fh=1111;lm=0,0     Falcon-Hunter reserves and lost major counts
;ep=e3,e4,e5        every square crossed by a multi-step pawn push
;m=Cb,Sd,cg,sf      Musketeer pieces and gate files
```

## Move notation

Long algebraic: `<from><to>[promotion]`.

Promotion suffixes: `q` queen, `r` rook, `b` bishop, `n` knight, `c` cannon,
`e` elephant. A bare promotion move auto-queens.

Reserve entries use `<piece>@<square>`, for example `f@e1` or `h@d8`.
Chess960 castling may be written as king-takes-rook, for example `b1a1`.

## `GET /health` and `GET /ready`

Both return `{"status":"ok"}`. `/ready` is identical because the engine has no
downstream dependency.

## `POST /start`

Request: `{}`. Response: `{"position": "<fen>"}`. Returns the fixed start, or a fresh
random start for `chess960` and `reallybadchess`.

## Repetition history

`/legal-moves`, `/apply-move` and `/analyze` accept an optional `history` array
with every position **before** the request's `position`, oldest first:

```json
{ "position": "<fen>", "history": ["<older fen>", "<newer fen>"] }
```

The engine hashes these FENs, so the move clocks do not matter. A position that
appears for the third time is a draw. `/legal-moves` and `/apply-move` report
`"gameOver": "draw"` with `"drawReason": "threefold-repetition"`. `/analyze`
scores a third occurrence as 0, so a winning search does not loop.

Callers may send only the recent tail (the platform sends 128 positions) to stay
under the engine's 64 KiB request body. The API keeps the full chain for its
authoritative draw check.

## `POST /legal-moves`

Request:

```json
{ "position": "<fen>", "history": [] }
```

Response:

```json
{
  "position": "<canonical fen>",
  "moves": [{ "notation": "a3a4" }, { "notation": "a3a5" }],
  "gameOver": null,
  "drawReason": null,
  "winner": null,
  "inCheck": false,
  "generatedBy": "variant-engine-shako"
}
```

- `gameOver`: `null`, `"checkmate"`, `"stalemate"`, `"draw"`, or `"win"`.
  `"win"` is used for Horde elimination, King of the Hill and
  three-check finishes.
- `drawReason`: `null`, `"threefold-repetition"`, `"fifty-move"`,
  `"insufficient-material"`, or `"stalemate"`.
- `winner`: `"white"`, `"black"`, or `null`.
- `inCheck`: informational; it never gates move legality.
- `generatedBy`: `variant-engine-<VARIANT_ID>`.

## `POST /apply-move`

Request:

```json
{ "position": "<fen>", "notation": "a3a5", "history": [] }
```

Success:

```json
{
  "position": "<new fen>",
  "sideToMove": "black",
  "gameOver": null,
  "drawReason": null,
  "winner": null,
  "inCheck": false
}
```

Rejected:

```json
{ "error": "illegal-or-unknown-move" }
```

Malformed FEN:

```json
{ "error": "invalid-position" }
```

The move is re-validated against the position's legal move list. The response
position is the canonical re-encoding, including the halfmove/fullmove clocks.

## `POST /analyze`

Request:

```json
{ "position": "<fen>", "depth": 5, "maxTimeMs": 5000, "history": [] }
```

- `depth` defaults to the variant profile's depth (5 for standard, 3 for ALL)
  and is clamped to `[1, 64]`.
- `maxTimeMs` is optional; `0` or omitted means no fixed budget.
- `history` is optional; see [Repetition history](#repetition-history).

Response:

```json
{
  "position": "<fen>",
  "depth": 5,
  "completedDepth": 5,
  "evaluationCentipawns": 14,
  "bestMove": { "notation": "a3a5" },
  "gameOver": null,
  "drawReason": null,
  "winner": null,
  "inCheck": false,
  "nodesSearched": 325901,
  "timeMs": 171
}
```

- `completedDepth` is the depth the search actually finished. A time-capped
  search can finish lower than `depth`. Callers that need a trustworthy result
  must key on `completedDepth`.
- `evaluationCentipawns` is white-positive. The internal search is
  side-to-move relative, so the wrapper flips the sign for Black.
- `bestMove` is `null` when the position is already decided.
- Mate scores are stored as large centipawn values near ±30,000. A consumer that
  wants "mate in N" must decode them.

## WASM exports

`src/wasm/bindings.c` exports:

```
wasm_init()
wasm_start(requestJson)       -> char*
wasm_legal_moves(requestJson) -> char*
wasm_analyze(requestJson)     -> char*
wasm_apply_move(requestJson)  -> char*
wasm_free_string(ptr)
```

Every returned string must be freed with `wasm_free_string` after
`UTF8ToString` reads it. The artifacts are ES modules with the factory name
`createVariantEngineModule`:

```
dist/wasm/engine-six.js
dist/wasm/engine-shako.js
```
