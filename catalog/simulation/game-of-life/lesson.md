## The idea

The board is a grid of cells, each alive (green) or dead (dark). Time moves in generations,
and every cell's fate in the next generation depends only on how many of its eight
neighbours are alive now:

- a live cell with two or three live neighbours survives;
- a dead cell with exactly three live neighbours comes alive;
- every other cell is dead in the next generation: a live cell with fewer than two dies of
  loneliness, and one with four or more dies of overcrowding.

Each generation is shown in two passes. First every cell is judged against the board as it
stands: cells that will be born turn yellow and cells that will die turn grey, and nothing
else changes. Then the decisions are carried out, the yellow cells turn green and the grey
ones go dark. The generation and the population are in the Variables panel, and the chart
plots the population generation by generation.

**Blinker and toad: two oscillators** shows the simplest repeating patterns: a row of three
that turns into a column and back, and two offset rows of three that rock back and forth.
**A glider on a wrapped board** shows a five-cell shape that rebuilds itself one cell
diagonally further on every four generations; the board wraps around, so after 32
generations it is back where it started. **R-pentomino: five cells that explode** grows from
5 cells to 34 in 18 generations (on an unbounded board it takes 1,103 generations to settle).
**Random soup that settles** fills a 10 by 10 board at random: 27 live cells die back, and
after 21 generations what remains is a still life, which the note points out.

## Why it works

The rule is applied to every cell *simultaneously*. That is the whole reason for the two
passes on screen: the new board is computed from a copy of the old one, so when the cell at
(3, 4) is judged, its neighbour at (3, 3) still shows its old state, even if (3, 3) has
already been judged to die. Updating in place would let early decisions leak into later
ones, and a glider would fall apart within a generation or two.

The rule is also *local* and *uniform*: the same rule everywhere, using only the eight
neighbours. Everything that moves on screen, the glider included, is a pattern of
information travelling through cells that never move themselves. Nothing in the rule
mentions gliders; they are a consequence of it.

On a bounded board, as in the soup and the R-pentomino, cells outside the board count as
dead. On a wrapped board (a torus), the row above the top row is the bottom row and the
column left of the first column is the last.

## Cost

One generation visits every cell and counts eight neighbours, so it costs `O(n)` time for a
board of `n` cells, and `O(n)` space for the second copy. Most of a typical board is empty
and stays empty, so serious implementations only look at cells near live ones (keeping a set
of live cells, or a list of changed ones), or use Hashlife, which memoises the evolution of
repeated blocks and can jump billions of generations ahead on regular patterns.

## Pitfalls

- **Updating in place.** The classic bug: the board changes while it is still being read.
  Always read from one board and write to another, then swap.
- **Counting the cell itself.** The neighbourhood is the eight cells around a cell, not
  nine.
- **Edges.** Decide whether the board is bounded or wrapped, and handle negative indices
  explicitly: `-1 % 16` is 15 in Python but -1 in C, C++, C#, Go, Java, Rust and
  TypeScript. The code adds the board size before taking the remainder so that all eight
  languages agree.
- **Stopping.** A board can settle into a still life, an oscillator or a moving pattern.
  Detecting "nothing changed" is easy, as the soup shows; detecting a cycle of any length
  needs a record of earlier boards (or their hashes).

## In practice

The Game of Life is the best known cellular automaton. It is Turing complete: with gliders
as signals, people have built logic gates, counters and whole computers on the board, which
also means that whether a pattern ever settles is undecidable in general. The same
"compute the next state of every cell from a copy of its neighbourhood" structure is behind
simulations of forest fires, epidemics and crystal growth, and behind image filters and the
stencil computations of physics codes, which run it on GPUs because every cell can be
computed in parallel.
