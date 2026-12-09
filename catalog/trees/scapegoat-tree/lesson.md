## The idea

A scapegoat tree is a binary search tree that stores nothing in its nodes but a key and
two links: no colours, levels or heights. It lets the tree become unbalanced, up to a
limit, and when a new key lands too deep it finds a subtree that is badly out of balance
and rebuilds that whole subtree perfectly balanced.

The limit depends only on the number of keys `n`. With the balance factor `α = 2/3` used
here, no key may be deeper than the *depth limit* `⌊log₃⁄₂ n⌋`, which grows by one each
time `n` grows by half. The variables show `size`, the depth of the key just inserted
and the current `depth limit`.

**Insert** works like an ordinary search tree: walk down with the pointer `cur` and hang
the new key on a missing link. If its depth is within the limit, that is all. Otherwise:

1. **Find the scapegoat.** Walk back up the path, counting the keys in each subtree; the
   notes `n=…` show the counts. Stop at the first node one of whose children holds more
   than 2/3 of its keys. That node, marked as the scapegoat, is not *α-weight-balanced*.
2. **Rebuild its subtree.** Detach it, read its keys in order into the array `keys` (the
   nodes come loose one by one), then build a perfectly balanced tree from the array: the
   middle key becomes the subtree's root, the middle of the left half its left child, and
   so on. The range `part` shows which part of the array is being built. Finally hang the
   new subtree where the old one was.

## Why it works

If every node on the path were α-weight-balanced, each step down would at least shrink
the subtree to 2/3 of its size, so after `d` steps a subtree of at least one key would
remain of a tree of size at most `n · (2/3)^d`: `d ≤ log₃⁄₂ n`. A key deeper than the
limit is therefore proof that some ancestor is out of balance, and the walk up must find
one: a scapegoat always exists.

The rebuild leaves a subtree of `m` keys perfectly balanced, of height `⌊log₂ m⌋`, which
is enough to bring the new key back within the limit. It also leaves every node in it
balanced, so that subtree cannot need another rebuild until `Ω(m)` further keys have been
inserted into it. Charging the `O(m)` cost of the rebuild to those inserts gives the
amortised bound.

## Cost

Search is `O(log n)` in the worst case, since the depth never exceeds `log₃⁄₂ n`, about
`1.71 log₂ n`. Insert is `O(log n)` amortised. A single insert can cost `O(n)`, when the
scapegoat is near the root: counting its subtree and rebuilding it each take time
proportional to its size. The rebuild needs a buffer of up to `n` keys, here the array
`keys`; there are ways to rebuild in place, without the buffer.

- **Ten keys in rising order: four small rebuilds keep the tree shallow.** Rising keys
  build a path down the right. The fifth key, 50, lands at depth 4 with a limit of 3, and
  20 is the scapegoat: three of the four keys below it are on its right. After that, 70,
  90 and 100 each trigger a rebuild, with scapegoats 40, 60 and 50. The rebuilt subtrees
  are small, so the tree stays within a level or two of perfect.
- **Eleven keys; the last lands too deep and ten of them are rebuilt.** The first ten
  keys make a lopsided tree that is still within the limit. The last key, 60, lands at
  depth 6 with a limit of 5. Walking up, the notes count 2, 3, 5 and 9 keys, and each of
  those nodes is still balanced enough; only 10, just below the root, has 9 of its 10 keys
  on one side. Its whole subtree is rebuilt, with 45 on top.
- **Keys in mixed order stay shallow: no rebuild is needed.** The keys arrive in an
  order that keeps the tree bushy. The deepest key is at depth 4 while the limit is 5,
  so the insert never goes beyond step one, and the tree costs no more than an ordinary
  search tree.

## Pitfalls

- **Choosing the wrong node.** The scapegoat must be an ancestor that is out of balance,
  not simply the parent of the deep key or the root. The first one found on the way up is
  a good choice: it is the smallest, so the rebuild is cheapest.
- **Floating-point logarithms.** Computing `⌊log₃⁄₂ n⌋` with floating point can be off by
  one at exact powers; this implementation finds the largest `h` with `3^h ≤ n · 2^h` in
  integers.
- **Counting sizes on every insert.** Sizes are only needed on the rare inserts that are
  too deep, and only along the path; storing a size in every node would add the overhead
  the design avoids.
- **Deletion.** Deleting keys never makes a path longer, but it lowers the depth limit. The
  usual rule rebuilds the whole tree once `n` falls below `α` times the largest size since
  the last full rebuild. This topic shows insertion only.

## In practice

Scapegoat trees were introduced by Galperin and Rivest (1993), building on Andersson's
general balanced trees (1989). They suit settings where nodes must stay small or where
rotations are awkward. The same idea, partial rebuilding, keeps structures balanced that
cannot be rotated at all, such as k-d trees and other multidimensional search trees.
The price is latency: most inserts are cheap and a few rebuild large subtrees, so they
are a poor fit where every operation has a deadline.
