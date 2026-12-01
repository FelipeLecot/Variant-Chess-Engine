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

# `six` — 6x6 chess without bishops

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
- Pawns: one-step push, two-step push from rank 2, diagonal capture, en passant.
- Promotion: rank 6, to queen, rook, or knight.
- Castling: disabled.
- Game end: checkmate, stalemate, insufficient material, fifty-move rule.

The variant is deliberately close to Los Alamos chess. The difference is that pawns here
may double-step and en passant is enabled, because the core treats those as standard
chess rules.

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
