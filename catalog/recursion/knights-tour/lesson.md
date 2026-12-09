## The idea

A knight's tour is a sequence of knight moves that lands on every square of the board exactly
once. The board shows it as the knight goes: each square gets the number of the move that
reached it, and the knight's square is highlighted.

Choosing moves at random quickly strands the knight: some square is left with no unvisited
neighbours, and once the knight is elsewhere it can never get back to it. In 1823 Warnsdorff
proposed a simple rule: **move to the square from which the knight would have the fewest
onward moves**. Squares near the edges and corners have few neighbours, so the rule visits
them early, while they can still be reached, and keeps the well-connected middle for later.

Before each move, every free square within reach briefly shows its count of onward moves.
The knight jumps to the smallest count. Ties go to the first square in a fixed clockwise
order of the eight moves.

The rule is a heuristic, so this version wraps it in backtracking. If the knight reaches a
square with no free square in reach before the board is full, the square is marked as a dead
end, its number is wiped, and the search returns to the previous square to try its next
choice in the same order. The `backtracks` variable counts these returns. When the last
square is numbered, it and the starting square are highlighted.

## Why it works

Backtracking makes the search complete: at every square it tries every free square in reach,
in some order, before giving up. So if a tour exists from the starting square, it is found,
and if the search gives up, there is none. **3 by 3: no tour exists** shows the second case.
The centre square of a 3 by 3 board cannot be reached by any knight move, so after 14
backtracks the search has tried everything and stops.

Warnsdorff's rule only changes the order of the choices. It does not make the search more or
less correct; it makes it fast. The squares most likely to be stranded are the ones with the
fewest free neighbours, and the rule takes them before their last neighbour is used up.

Some starting squares have no tour for a simpler reason. A knight always moves between a
light and a dark square. A 5 by 5 board has 13 squares of the corner's colour and 12 of the
other, so a tour of all 25 must start and end on the corner's colour. From any other square
the search would try everything before giving up.

## Cost

When the rule never meets a dead end, each of the `n²` moves looks at up to 8 squares and
counts up to 8 onward moves for each: `O(n²)` work in all. **5 by 5 from the corner** and
**8 by 8 from the corner** never backtrack. **6 by 6: the rule meets dead ends** starts from
d4, where the fixed tie-breaking order leads into dead ends; the search backs up 27 times
before it finds a tour.

Without the rule, plain backtracking in a fixed move order can take millions of moves on an
8 by 8 board, and proving that no tour exists, as on 4 by 4 boards or the wrong colour of a
5 by 5, means exploring the whole tree. The worst case is exponential either way; the rule
only makes it rare.

## Pitfalls

- **Forgetting to unmark a square** when backing up. Later branches then see it as visited
  and miss tours that pass through it.
- **Counting the knight's own square** as an onward move. A neighbour's count must only
  include squares that are still free.
- **Trusting the rule alone.** With a fixed tie-break it does hit dead ends, as **6 by 6:
  the rule meets dead ends** shows, and on large boards it fails more often. Better
  tie-breaking rules, comparing the onward counts of the tied squares' neighbours, reduce
  failures a lot but do not remove the need for a fallback.
- **Expecting a closed tour.** A closed tour ends a knight's move away from its start, so it
  can be repeated as a cycle. The search here finds open tours; it would need an extra check
  at the last square for closed ones.

## In practice

The knight's tour is a Hamiltonian path problem on the knight's-move graph. Hamiltonian path
is NP-complete in general, but this particular graph is regular enough that tours exist on
every `n` by `n` board for `n ≥ 5`, and there are divide and conquer constructions that
build one in linear time by joining tours of small boards. Warnsdorff's rule matters beyond
chess puzzles: choosing the most constrained option first is the same idea as the "minimum
remaining values" heuristic in constraint solvers, which [dancing links](../dancing-links/)
uses when it picks the column with the fewest options.
