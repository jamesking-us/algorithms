## The idea

An exact cover problem gives a set of **items** and a list of **options**, each option a
subset of the items. The task is to pick options so that every item is in exactly one of
them. In the **options** table the items are the columns `a`, `b`, `c`, ... and each row is
an option, with a 1 under the items it contains. **Knuth's example: one exact cover** has
seven items and six options, and the answer is options A, D and E.

Knuth's Algorithm X solves it by backtracking. Pick an item that is not covered yet. Some
option must cover it, so try each option that contains it in turn. Choosing an option covers
its items, and every other option that shares one of those items can no longer be used, so it
is removed. Then solve what is left the same way. When no items remain, the chosen options
are an exact cover. When an item remains that no option can cover, this branch fails.

The item to branch on is the one with the **fewest options left**. The **sizes** table above
the options keeps that count for each item, and the search reads it to choose. An item with a
count of 1 forces its option; an item with 0 ends the branch at once, which the trace shows by
flashing its size cell.

On screen, chosen options are highlighted, and covered items and removed options turn grey.
Each `search` frame on the call stack is one chosen option deeper.

## Why it works

Every exact cover contains exactly one option for the chosen item. Trying each option for
that item, and nothing else, therefore splits the remaining search into cases that do not
overlap and miss nothing. Removing the options that clash with a choice is safe, because no
exact cover could include both. So the search finds every exact cover exactly once.

**Dancing links** is how the removing and restoring is done. Each 1 in the table is a node in
two circular doubly linked lists: its row and its column. Removing node `x` from its column
takes two assignments: `x.up.down = x.down` and `x.down.up = x.up`. Node `x` still points to
its old neighbours, so putting it back is just `x.up.down = x` and `x.down.up = x`. To
**cover** an item, unlink its column header and, for every option in that column, unlink the
option's other nodes from their columns. **Uncover** does exactly the same steps in exactly
the reverse order, so every node goes back into the gap it left, and after the search all the
links are as they started.

## Cost

Exact cover is NP-complete, so in the worst case the search tree is exponential. What dancing
links buys is that each step is cheap. Covering costs time in proportion to the nodes it
unlinks, with no copying of the table, and the column sizes are always at hand for choosing
the branch. Choosing the item with the fewest options keeps the tree narrow: on **Knuth's
example: one exact cover** the search makes only 6 calls. **Three exact covers** finds all
three solutions in 7 calls, and **No exact cover** gives up after 4, because five items cannot
be covered exactly by options of two items each.

The memory is one node per 1 in the table plus one header per item.

## Pitfalls

- **Uncovering in the wrong order.** Links put back in a different order than they were
  removed can rejoin a node next to a neighbour that is not there yet, and the table is
  corrupted. The reverse order is what makes "remember the neighbours" correct.
- **Forgetting the sizes.** If unlinking a node does not lower its column's size, the search
  picks badly or misses dead ends.
- **Choosing the first item instead of the smallest.** The search is still correct but the
  tree can be far larger, since a forced choice is only discovered later.
- **Storing a solution by reference.** The list of chosen options keeps changing; copy it.

## In practice

Many puzzles are exact cover problems in disguise. A Sudoku is one with 324 items (each cell
filled, each digit once per row, column and box) and 729 options, one per digit per cell.
Polyomino tilings, such as fitting the twelve pentominoes in a rectangle, put each square and
each piece in the item list. N-Queens fits once items that may be covered at most once,
rather than exactly once, are allowed. Knuth's DLX solves these in milliseconds to seconds.
For larger combinatorial problems, SAT and constraint solvers take over, but they rely on
the same two ideas: branch on the most constrained choice, and make undo cheap.
