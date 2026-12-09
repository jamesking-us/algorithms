## The idea

Wave function collapse (Maxim Gumin, 2016) fills a grid with tiles so that every pair of
neighbouring tiles obeys a set of rules. The **rules** table on the left lists them: a 1
where the row's tile may sit next to the column's tile. Each cell of the **world** starts
with every tile possible, and the number in a cell is how many are still possible. The
name borrows from quantum mechanics: a cell is in a superposition of tiles until it is
observed.

1. **Observe.** Pick the undecided cell with the fewest possible tiles, at random among
   ties. It turns orange. Choose one of its tiles at random, in proportion to the tile
   weights, and the cell takes that tile's colour.
2. **Propagate.** Each neighbour keeps only the tiles that some remaining tile of the
   changed cell allows next to it. Every neighbour that loses a tile has changed too, and
   passes the change on to its own neighbours. The numbers drop as the news spreads; a
   cell left with one tile is decided and takes its colour without being observed.
3. Repeat until every cell is decided, or until some cell has no tile left: a
   **contradiction**.

In **Sea, coast and land: the coast always lies between**, sea may not touch land, so the
rules force a coast between them: a cell next to the sea drops land and its number falls
from 3 to 2. **Four terrains, with weights** adds mountains, which may only touch land and
other mountains, and weights sea, land and mountain three times as heavily as coast;
4 of its 48 cells are decided by propagation alone. **Neighbours must differ: a
contradiction and a fresh start** colours a 4 × 6 grid with three colours, no two
neighbours alike. After 14 observations a cell is hemmed in by all three colours and is
left with 0 tiles; the grid is cleared, and the second attempt succeeds.

## Why it works

Propagation never removes a tile that could still appear in a valid completion of the
current choices: a tile is dropped only when no remaining tile of a neighbour may sit next
to it. So whenever every cell is decided, every pair of neighbours is allowed. What
propagation does not guarantee is that a completion exists: it only checks pairs of
neighbours, and the neighbours of a cell can each leave it some tile while together they
rule out every tile. That is the contradiction of the third input.

Observing the cell with the fewest options first is a heuristic from constraint solving
(the "most constrained variable"): a cell with few options is the likeliest to be painted
into a corner, so it is better decided while it still has a choice. Gumin's version uses
the Shannon entropy of the weighted options, which also breaks ties between cells with the
same count; counting tiles is the same idea without logarithms.

## Cost

For `n` cells and `T` tiles, each observation scans all cells to find the fewest options,
`O(n)`, and there are at most `n` observations: `O(n²)` in all for the scans (a priority
queue brings this down to `O(n log n)`). A cell's options only shrink, so over a whole
attempt each cell changes at most `T` times and propagation does `O(n · T²)` work in
total. Storing the options takes `O(n · T)` bits. With restarts there is no bound: for
rules that can never be satisfied, the loop never ends.

## Pitfalls

- **Restart is not backtracking.** This version throws everything away after a
  contradiction. Large grids with tight rules can fail almost every time; practical
  implementations backtrack, or generate in chunks and retry only the chunk that failed.
- **Unsatisfiable rules.** If no tiling exists at all, restarting forever is the result.
  Make sure some tile may sit next to itself, or cap the number of attempts.
- **Only local rules.** The rules see one neighbour at a time, so large-scale structure,
  such as one connected continent or a river that reaches the sea, needs extra constraints
  or a second pass.
- **Weights matter.** Equal weights on the coastline input would make coast as common as
  sea and land; weights are how the designer controls the look.

## In practice

Wave function collapse generates levels, towns and maps in games such as *Caves of Qud*,
*Bad North* and *Townscaper*, and textures from a small sample image whose overlapping
patches serve as tiles. Under the name it is constraint satisfaction with arc consistency
(the AC-3 propagation of Mackworth, 1977) and a randomised choice of value: the same
machinery as Sudoku solvers and Paul Merrell's earlier model synthesis.
