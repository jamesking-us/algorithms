## The idea

Merging two sorted runs takes one comparison per output value: compare the two heads, output
the smaller. With `k` runs, comparing all `k` heads every time costs `k - 1` comparisons per
value. A tournament tree brings that down to `log₂ k` by remembering the results of earlier
matches.

The runs are the rows `run A`, `run B`, ...; the `head` pointer on each is the next value it
has to offer, and values already output are marked done. The row `tree` is a complete binary
tree stored as a binary heap is, with the tree it stands for drawn above it. Its last `k`
positions are the **leaves**, one per run, and each holds that run's head. Every inner node
holds the winner of the match between its two children: the smaller value. The root, position
0, therefore holds the smallest head of all. The row `output` fills from the left.

- **Build.** Load every leaf, then play each inner node's match, from the last inner node back
  to the root, so that both children have been decided before their parent plays.
- **Merge step.** Output the root. The value came from one run, named by `winner` in the panel.
  That run's leaf takes its next head, and the matches on the path from that leaf up to the
  root are replayed. Those are the marked nodes. No other match can have changed, because no
  other match involved the leaf.

In **Four runs of four: every output replays two matches**, four leaves make a tree of height
two, so every output costs exactly two replays.

## Why it works

Each inner node holds the smallest head among the leaves below it. This is true after the
build, because every match is played after its children's. A merge step changes exactly one
leaf, and the only nodes whose subtrees contain that leaf are its ancestors. Replaying them
from the bottom up restores the rule at each of them in turn, and every other node still holds
the minimum of an unchanged set of leaves. So the root is always the smallest remaining value,
and the output is sorted.

A run that is used up leaves its leaf empty. An empty side loses every match without a
comparison, so the other side wins by walkover. **Runs of different lengths: a used-up run
loses every match** empties `run C` after its only value, and from then on the matches at its
leaf are walkovers. When `k` is not a power of two the tree is rounded up and the extra leaves
are empty from the start: **Five runs in a tree of eight leaves** has three of them.

On a tie, the left side wins. The left leaf of every match is a run with a smaller letter, so
among equal values the one from the earlier run is output first. **Equal values: the left run
wins a tie, so the merge is stable** shows the 2s from `run A` and `run B` and the 5s from all
three runs leaving in run order.

## Cost

| Step | Time |
|---|---|
| Build | k - 1 matches |
| Each output value | ⌈log₂ k⌉ matches |
| Merge of n values in total | O(n log k) |
| Memory | 2k - 1 tree nodes, besides the runs |

The Operations panel for **Four runs of four: every output replays two matches** shows 29
comparisons for sixteen values, against 48 for comparing all four heads every time. The
difference grows with `k`: for 64 runs it is 6 comparisons per value instead of 63.

A binary heap of heads gives the same O(log k), but its sift-down makes two comparisons per
level, against one here: the replay path is fixed, so there is nothing to choose.

## Pitfalls

- **Replaying the wrong path.** Only the path from the leaf that changed needs replaying, and
  it must go from the bottom up.
- **Empty runs.** A used-up run needs a value that loses every match. A sentinel such as
  "infinity" works when one exists; this implementation records that the leaf is out of the
  game instead, so any integer can be merged.
- **Ties.** If ties go to the right side, or are broken by whichever comparison happens to be
  written first, equal values from different runs can come out in any order, and a merge sort
  built on top is no longer stable.
- **Leaf positions.** With `L` leaves stored after `L - 1` inner nodes, leaf `r` is at
  `L - 1 + r`. Off-by-one errors here pair the wrong runs.

## In practice

Tournament trees drive k-way merging in external sorting, where sorted runs on disk are merged
with as few passes as memory allows, and the merge phase of database sort operators. The
variant usually used there is the **loser tree**: each inner node stores the loser of its match
and the overall winner sits above the root. A replay then compares the new leaf only with the
stored losers on its path, and never has to read the sibling, which saves memory accesses.

Library merges of many sequences (Python's `heapq.merge`, Guava's `Iterators.mergeSorted`) usually
use a binary heap instead, which is simpler and close enough for small `k`. The same tree, with
matches decided by largest instead of smallest, also gives the classic result that the second
largest of `n` values needs only `n + ⌈log₂ n⌉ - 2` comparisons: it must have lost to the
winner in one of the winner's matches.
