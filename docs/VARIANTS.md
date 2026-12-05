# Variants

Both current variants use a rectangular cell grid. Files are letters starting at `a`;
ranks are numbers starting at `1`. A FEN lists ranks from the highest rank down to rank 1.

## FEN grammar

```
<placement> <side> <castling> <en-passant> <halfmoves> <fullmoves>
```

- `placement`: ranks separated by `/`. Each rank is a run-length string. Digits are
  consecutive empty cells; a 10x10 board therefore uses `10` for a full empty rank.
  Uppercase is White, lowercase is Black.
- Piece letters: `P N B R Q K C E` (cannon `C`, elephant `E`).
- `side`: `w` or `b`.
- `castling`: `-` or a subset of `KQkq` in that order.
- `en-passant`: `-` or a target square such as `a4`.
- `halfmoves`, `fullmoves`: optional integers, default `0` and `1`.

The castling and en-passant fields may be omitted. The parser accepts redundant rights;
move generation verifies that the king and rook are actually on their home squares.

## Move notation

Long algebraic: `<from><to>[promotion]`, for example `f2h2`, `a9a10q`.

Promotion suffixes:

| Letter | Piece |
| --- | --- |
| `q` | queen |
| `r` | rook |
| `b` | bishop |
| `n` | knight |
| `c` | cannon |
| `e` | elephant |

A promotion move without a suffix auto-queens when parsed. UCI output always includes
the suffix for a promotion.

---

# `six` — Los Alamos chess

```
rnqknr/pppppp/6/6/PPPPPP/RNQKNR w - - 0 1
```

```
6  r n q k n r
5  p p p p p p
4  . . . . . .
3  . . . . . .
2  P P P P P P
1  R N Q K N R
   a b c d e f
```

- Board: 6 files (`a`-`f`), 6 ranks (1-6).
- Pieces: rook, knight, queen, king, knight, rook. **No bishops.**
- Pawns: one-step push only, diagonal capture. No double-step, no en passant.
- Promotion: rank 6, to queen, rook, or knight (not bishop).
- Castling: disabled.
- Game end: checkmate, stalemate, insufficient material, fifty-move rule.

Rules follow Los Alamos chess: https://en.wikipedia.org/wiki/Los_Alamos_chess

---

# `shako` — 10x10 Shako

Shako by Jean-Louis Cazaux (1997). The setup keeps the orthodox army together and adds
two cannons and two elephants per side.

```
c8c/ernbqknbre/pppppppppp/10/10/10/10/PPPPPPPPPP/ERNBQKBNRE/C8C w KQkq - 0 1
```

```
10  c . . . . . . . . c
 9  e r n b q k n b r e
 8  p p p p p p p p p p
 7  . . . . . . . . . .
 6  . . . . . . . . . .
 5  . . . . . . . . . .
 4  . . . . . . . . . .
 3  P P P P P P P P P P
 2  E R N B Q K B N R E
 1  C . . . . . . . . C
    a b c d e f g h i j
```

- Board: 10 files (`a`-`j`), 10 ranks (1-10).
- Pieces per side: king, queen, 2 rooks, 2 bishops, 2 knights, 2 cannons, 2 elephants,
  10 pawns.
- Pawns: one-step push, two-step push from rank 3, diagonal capture, en passant.
- Promotion: rank 10 (rank 1 for Black), to queen, rook, cannon, bishop, knight, or
  elephant.
- Game end: checkmate, stalemate, insufficient material, fifty-move rule.

## Cannon

Moves like a rook when not capturing. To capture, it must jump over exactly one screen
piece (of either color) and land on an enemy piece immediately beyond that screen.

Consequences:

- A cannon cannot capture the screen itself.
- A cannon cannot jump over two pieces.
- A cannon cannot jump over a piece to reach an empty square.
- A cannon gives check when the enemy king is the first occupied square after exactly one
  screen.

## Elephant

Moves one or two squares diagonally. The two-square move jumps; the intermediate square
may be occupied.

This is the fers (one diagonal) plus alfil (two diagonals) of shatranj, so the elephant
always stays on one square color.

## Castling

The king starts on `f2` (`f9` for Black). The rooks start on `b2` and `i2`
(`b9` and `i9`).

| Side | King | Rook |
| --- | --- | --- |
| White kingside | `f2` to `h2` | `i2` to `g2` |
| White queenside | `f2` to `d2` | `b2` to `e2` |
| Black kingside | `f9` to `h9` | `i9` to `g9` |
| Black queenside | `f9` to `d9` | `b9` to `e9` |

Conditions are the orthodox ones: the relevant right is still held, the path is empty,
the king is not in check, and it does not pass through or land on an attacked square.

Rights are lost when the king moves, when a rook leaves its home square, or when a rook
is captured on its home square. A rook that returns to its home square does not regain
the right.

## Insufficient material

The engine treats these as draws:

- king vs king
- king plus one knight, bishop, or elephant vs king

Cannons are deliberately excluded from that shortcut: a cannon needs a screen, so its
endgame value is not comparable to a bishop's.

Repeat positions are also draws: the JSON layer counts the optional `history` array and
ends the game when a position appears for the third time. The fifty-move rule uses the
FEN halfmove clock (`halfmoves >= 100`). Both are chess-wide rules, so every variant build
uses them.

---

# 8x8 flat variants

These modes use an 8x8 board and the shared `src/variants/common8.h` geometry. Each
still owns one `src/variants/<name>/variant.c` and one build entry.

## Extended FEN letters

| Letter | Piece | Movement |
| --- | --- | --- |
| `P` | pawn | push, double-step, diagonal capture, en passant |
| `N` | knight | (1,2) leaper |
| `B` | bishop | diagonal rider |
| `R` | rook | orthogonal rider |
| `Q` | queen | bishop + rook |
| `K` | king | one-step leaper |
| `C` | cannon | rook-like quiet moves, capture over one screen |
| `E` | elephant | fers + alfil leaper |
| `D` | Berolina pawn | diagonal push, straight capture |
| `F` | falcon | forward bishop, backward rook |
| `H` | hunter | forward rook, backward bishop |
| `L` | chancellor | rook + knight |
| `A` | archbishop | bishop + knight |
| `Z` | amazon | queen + knight |
| `G` | grasshopper | jump one piece, land immediately beyond |
| `I` | nightrider | repeated knight leaps in a line |
| `M` | camel | (1,3) leaper |
| `J` | zebra | (2,3) leaper |
| `W` | wazir | one orthogonal step |
| `X` | ferz | one diagonal step |
| `O` | commoner | one step in any direction, not royal |

## Extended FEN fields

Variant state is appended after the six standard fields as a seventh token:

```text
;checks=20          three-check counters: white, black
;fh=1111;lm=0,0     Falcon-Hunter in hand (Wf, Wh, Bf, Bh) and lost majors
;ep=e3,e4,e5        every square crossed by a multi-step pawn push
;m=Cb,Sd,cg,sf      Musketeer pieces and gate files
```

## Move notation

Long algebraic: `<from><to>[promotion]`. Reserve entries use
`<piece>@<square>`, for example `f@e1` for a falcon and `h@d8` for a hunter.
Chess960 castling may be written as king-takes-rook, for example `b1a1`.

## `horde`

```text
rnbqkbnr/pppppppp/8/1PP2PP1/PPPPPPPP/PPPPPPPP/PPPPPPPP/PPPPPPPP w kq - 0 1
```

White has 36 pawns and no king. Black has the normal army. White wins by
checkmate; Black wins by capturing every white pawn. A kingless side with no
legal moves loses rather than stalemating.

## `doublechess`

```text
rnbqkbnrrnbqkbnr/pppppppppppppppp/16/16/16/16/16/16/16/16/PPPPPPPPPPPPPPPP/RNBQKBNRRNBQKBNR w HAPIhapi - 0 1
```

Hayward Double Chess: 16x12, two complete armies per side. Each side has two
royal kings and checkmating either one wins. Pawns may move one to four squares
from their starting rank; a pawn that crosses several squares may be taken en
passant on any of them. Each king may castle with the two rooks on its own half
of the board. The castling field uses Shredder letters for all four rooks per
side, and a multi-step push appends `;ep=` with every crossed square.

## `musketeer`

```text
rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1 ;m=Cb,Sd,cg,sf
```

Musketeer Chess 1.0 by Zied Haddad. The 8x8 play area is standard chess. Each
side selects two of ten musketeer pieces and stores them behind its back rank.
A stored piece gates in automatically when its gate helper first leaves its
home square; if the helper is captured first, the stored piece is lost. Pawns
may promote to either selected musketeer piece. The `;m=` extension lists the
four selected pieces and their gate files: white first, white second, black
first, black second. A token ending in `-` (for example `C-`) keeps the selected
type for promotion but means its gate is gone because the piece entered or was
lost.

## `berolina`

```text
rnbqkbnr/dddddddd/8/8/8/8/DDDDDDDD/RNBQKBNR w KQkq - 0 1
```

Berolina pawns push diagonally and capture straight forward. A double diagonal
push is allowed from the start rank. En passant is supported; on a mixed board,
only same-kind pawns can capture each other en passant.

## `falconhunter`

```text
rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1 ;fh=1111;lm=0,0
```

Falcon moves forward as a bishop and backward as a rook. Hunter moves forward as
a rook and backward as a bishop. Neither moves along a rank.

Both fairy pieces start in reserve. After losing a queen, rook, bishop, or
knight, a player may enter one on an empty home-rank square. After a second such
loss, the remaining fairy may enter. Entries are written `f@e1` / `h@e1`.

## `chess960`

A legal random back rank is generated at game start: bishops on opposite
colors, king between the rooks. Castling origins are stored per position, and
FEN uses Shredder file letters such as `HAha`. The king may move zero or more
squares; the rook may cross the king's path. UCI output uses king-takes-rook
notation for castling.

## `reallybadchess`

Each side gets a random back rank built from a pool of pawns, knights, bishops,
rooks, and queens, plus exactly one king. Standard pawns remain on rank 2/7.
The generated position is checked so neither king starts in check.

## `kingofthehill`

Standard chess, but a king reaching d4, e4, d5, or e5 wins immediately.

## `threecheck`

Standard chess, but the first player to give three checks wins. Check counters
are stored in the FEN extension.

## `all`

```text
rnbqkalz/pppppppp/fhgimjwx/2doce2/2DOCE2/FHGIMJWX/PPPPPPPP/RNBQKALZ w - - 0 1
```

A fixed showcase position containing every supported piece kind on both sides.
The same binary accepts arbitrary mixed FENs with any subset of the extended
letters, so it is the "ALL engine" path for custom boards.

## Piece showcase modes

- `grasshopper`: knights replaced by grasshoppers (`G`).
- `chancellor`: queen replaced by a chancellor (`L`).
- `archbishop`: queen replaced by an archbishop (`A`).
- `amazon`: queen replaced by an amazon (`Z`).
- `nightrider`: knights replaced by nightriders (`I`).
- `camel`: knights replaced by camels (`M`).
- `zebra`: knights replaced by zebras (`J`).
- `cannon`: rooks replaced by cannons (`C`).

## Castling styles

`CastlingRules.style` selects the rule:

- `CASTLE_STYLE_CLASSIC`: the king moves two squares toward the rook; the rook
  lands on the square the king crossed. Used by standard 8x8, Horde, Double Chess,
  the showcase modes, and Shako.
- `CASTLE_STYLE_CHESS960`: the king ends on the g-file or c-file; the rook ends
  on the f-file or d-file. The origins come from `Board.castlingKingHome` and
  `Board.castlingRookHome`.
- Embassy uses explicit destinations: king e1 to h1/b1, rook j1/a1 to g1/c1
  (Black mirrors on rank 8). The king and rooks start on e1/e8 and a1/j1, a8/j8.
