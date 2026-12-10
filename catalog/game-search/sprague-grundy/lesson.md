## The idea

In **Nim** two players take turns removing counters from heaps; on a turn a player takes any
number of counters from one heap, and the player who cannot move (because every heap is empty)
loses. Many games are **sums** like this: several independent parts, and on each turn the player
picks one part and makes a move in it. The question is who wins, and with which move.

The **Sprague-Grundy theorem** answers it for every such game where both players have the same
moves and the last player able to move wins. Give each position a **Grundy number**: the
**mex** (minimum excluded value) of the Grundy numbers of the positions one move away, that is,
the smallest non-negative integer that no move reaches. A position with no moves has Grundy
number 0. Then:

- a single part is lost for the player to move exactly when its Grundy number is 0;
- a sum of parts behaves like one Nim heap whose size is the **XOR** of the parts' Grundy
  numbers. The sum is lost for the player to move exactly when that XOR is 0.

The topic plays **subtraction games**: a move takes one of a fixed set of amounts from one heap
(Nim itself allows every amount). The `grundy` array is filled from heap size 0 upwards, with the
pointer `n` on the size being worked out. Row `n` of the `reached` table records which Grundy
numbers the moves reach: the cell in column g shows the move, such as `-3`, that first reaches a
heap with Grundy number g. The first empty cell of the row is the mex, marked **Mex**, and it is
written into `grundy[n]`. Sizes whose Grundy number is 0 are marked **Lost for the mover**.

Then the `heaps` array is scored: the Grundy numbers of the heaps are XORed together in the `XOR`
variable. If the XOR is not 0, the trace makes the move that brings it back to 0 and marks the
heap as the **Winning move**.

## Why it works

Two facts about the mex carry the argument. From a position with Grundy number g, there is a
move to a position with every smaller Grundy number (otherwise the missing one would be the mex),
and there is no move to a position with Grundy number g itself (it is excluded by definition).
So a heap with Grundy number g behaves exactly like a Nim heap of g counters, except that it may
also have moves that *raise* its number; those do not help, because the opponent can answer them
by lowering the number straight back.

For Nim, Bouton's argument then finishes the job. If the XOR of the heaps is 0, any move changes
one heap and so makes the XOR non-zero. If the XOR x is not 0, look at its highest set bit; some
heap g has that bit set, and g XOR x is smaller than g, so a move from g to g XOR x exists and
makes the total XOR 0. The player who always hands over an XOR of 0 always has a reply, and the
final position, all heaps at 0, has XOR 0: it is the opponent who runs out of moves.

- **nim**: ordinary Nim, where any amount up to 7 may be taken. Each heap's Grundy number is its
  own size, so the `grundy` array reads 0, 1, 2, … 7. Heaps 3, 5 and 7 XOR to 1; taking 1 from
  heap 0 leaves 2, 5 and 7, which XOR to 0.
- **take-up-to-three**: a move takes 1, 2 or 3. The Grundy numbers repeat 0, 1, 2, 3, so the
  lost positions are the multiples of 4. Heaps 5, 6 and 9 have Grundy numbers 1, 2 and 1, XOR 2;
  taking 2 from the heap of 6 brings its number to 0.
- **take-one-three-four**: a move takes 1, 3 or 4. The pattern is less obvious, 0, 1, 0, 1, 2,
  3, 2, repeating every 7, and the table shows why: row 4, for instance, reaches Grundy numbers
  1 (by `-1`) and 0 (by `-4`) and so gets 2. Heaps 6, 10 and 13 have Grundy numbers 2, 1 and 2,
  XOR 1, and taking 1 from the heap of 10 wins.
- **lost-position**: a move takes 2 or 3, so heaps of 0 and 1 are both dead ends. Heaps 4, 9 and
  6 have Grundy numbers 2, 2 and 0: the XOR is 0 and the caption reports that every move loses.

## Cost

With heaps up to size n and k allowed moves, each of the n + 1 Grundy numbers looks at k
positions: O(n · k) time. A heap has at most k options, so its Grundy number is at most k, and
the `reached` table needs only k + 1 columns. The array takes O(n) space. Scoring h heaps and
finding the winning move takes O(h · k) more.

## Pitfalls

- **XOR, not the sum.** Adding the Grundy numbers gives the wrong answer: heaps 1, 2 and 3 in Nim
  add to 6 but XOR to 0, and are lost for the mover.
- **The theorem needs normal play.** It covers games where the player who cannot move *loses*.
  In **misère** play, where the last player to move loses, the Grundy numbers of a sum no longer
  combine by XOR; misère Nim has its own special rule, and most misère games are much harder.
- **Impartial games only.** Both players must have the same moves from every position. In chess
  or Go the pieces belong to one side, so Grundy numbers do not apply (combinatorial game theory
  has a richer theory for those).
- **Mind the largest heap.** The Grundy numbers must be computed up to the largest heap in the
  sum, and a move must never index below 0.

## In practice

Grundy numbers are a staple of programming contests, where a game splits into independent parts:
coins on a strip, piles that may also be split in two, tokens on a graph. Computing the numbers
for small sizes and spotting a period, as **take-one-three-four** does, is a common way to handle
large heaps. The theory also underlies the analysis of endgames in Go, where the board breaks into
independent regions, and of many puzzles collected in Berlekamp, Conway and Guy's *Winning Ways*.
