## The idea

Picture an abacus turned on its side: vertical rods, and beads that can slide down them. Write
each value as a row of beads: value 5 puts one bead on each of the first five rods. Then let
gravity act. On every rod the beads slide down and pile up at the bottom. Now read the rows
from the top: each row holds a run of beads from the left, and the runs grow from top to
bottom. The values come out sorted.

The table `beads` is the abacus. Its rows are the values `a[0]`, `a[1]`, ..., and its
columns are the rods 1, 2, ..., up to the largest value. The sort has three phases, announced
in the captions:

1. **Thread** the beads: row `i` gets `a[i]` beads, pushed to the left.
2. **Let them fall**, one rod at a time. The variables `rod` and `beads on the rod` show which
   rod is settling and how many beads it holds; a bead leaves a cell high up and one appears
   at the bottom of the pile.
3. **Read** the rows from the top, counting the beads in each, and write the counts back
   into `a`.

It only works for **non-negative integers**: a value is a number of beads.

## Why it works

Rod `c` holds one bead for every value larger than `c - 1`, that is, for every value of at
least `c`. Gravity does not change that count; it only moves those beads to the bottom rows.
So after the fall, row `r` (counting from the bottom) has a bead on rod `c` exactly when at
least `r + 1` values are at least `c`.

Now count the beads in the `k`-th row from the bottom: it has a bead on rods `1..v`, where
`v` is the largest value such that at least `k` values are at least `v`. That is precisely the
`k`-th largest value. The bottom row holds the largest, the top row the smallest.

## Cost

The beads are the work. Threading places `S` beads, the sum of the values (30 for **Random,
8 values**), and the simulated fall visits every cell of the `n × max` table. So the
software version costs `O(n · max)` time and memory, and it is worth running only when the
values are small compared with `n`.

Each falling rod moves a bead only where something actually changes: **Already sorted: no
bead moves** is already piled up, and phase 2 writes nothing at all. **Reversed: beads fall on
every rod** moves 9 of its 21 beads.

The appeal of bead sort lies elsewhere. Physical beads all fall at once, so with gravity (or
with hardware that moves every bead of a rod in one step) the fall takes time proportional to
the height of the rods, or `O(√n)` for free fall, independent of how many rods there are.

## Pitfalls

- **Negative numbers.** There is no such thing as a negative number of beads. Shift the
  values first by subtracting the minimum, and add it back when reading.
- **Large values.** The table has as many columns as the largest value: sorting the values
  3 and 1,000,000 needs a million rods.
- **Reading the wrong way.** Rows read from the top give rising order; from the bottom,
  falling.
- **Thinking it moves values.** Values are never compared or swapped. Beads move, and the
  values are rebuilt from bead counts at the end, so bead sort cannot sort records carrying
  other data.

## In practice

Bead sort was described by Joshua Arulanandham, Cristian Calude and Michael Dinneen in 2002
as a natural algorithm, a computation done by a physical process. It is a teaching example
and a model for analogue and hardware sorting rather than a software sort: on a computer,
**counting sort** does the same job for small non-negative integers in `O(n + max)`, and the
rod counts here are exactly a cumulative count table. Its close relative **spaghetti sort**
sorts rods of uncooked spaghetti by standing them on a table and lowering a hand onto the
tallest.
