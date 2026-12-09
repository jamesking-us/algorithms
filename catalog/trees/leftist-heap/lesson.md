## The idea

A leftist heap is a heap-ordered binary tree built for one operation: merging two heaps
quickly. Every other operation is a merge.

Each node stores its *null-path length*, `npl`: the number of edges on the shortest path
from the node down to a missing child. A node with a missing child has `npl = 0`, and an
empty tree counts as −1. The notes on the nodes show it. The heap keeps one extra rule:

- **Leftist rule:** at every node, `npl(left) ≥ npl(right)`.

So the shortest way down is always on the right, and the *right spine*, the path from the
root that always goes right, is short. The variables show the size of each heap and the
length of its right spine.

**Merge** of two heaps `a` and `b` walks down both right spines at once:

1. If the root of `b` is smaller, swap the names, so `a` has the smaller root. It stays on
   top.
2. Cut off `a`'s right subtree and merge it with `b`, recursively. The call stack shows
   one `merge` frame per step down the spines.
3. Hang the result on the right of `a`. If its `npl` is larger than that of `a`'s left
   child, the two children swap sides; the note says so.
4. Update `npl(a)` to `npl(right) + 1`.

**Insert** merges the heap with a one-node heap. **Extract-min** removes the root and
merges its two subtrees. **Union** merges two whole heaps.

## Why it works

Merge keeps the heap order because the smaller of the two roots is always the one kept on
top. It keeps the leftist rule because step 3 checks it at every node whose right child
changed, and only nodes on the path walked have new children.

The rule bounds the right spine. If the right spine of a tree has `r` nodes, every path
from the root has at least `r` nodes before it falls off, so the top `r` levels are full
and the tree has at least `2^r − 1` nodes. A heap of `n` values therefore has a right
spine of at most `log₂(n + 1)` nodes, however unbalanced the tree is on the left.

## Cost

Each recursive call steps down one right spine, so merging heaps of sizes `n₁` and `n₂`
makes at most `log₂(n₁ + 1) + log₂(n₂ + 1)` calls: `O(log n)` in the worst case. Insert,
extract-min and union all cost the same; finding the minimum is `O(1)`.

- **Merge a heap of 6 and a heap of 7, then take the smallest** builds `H1` and `H2`
  side by side, then merges them. The union needs only three `merge` calls, and the
  13-node result has a right spine of 3. Taking out 7 merges the root's two subtrees in
  four calls.
- **Eight keys in falling order make a long left path, then two inserts and two
  extractions.** Each new key is the smallest so far, so it becomes the root and the old
  heap goes to its left: a path eight nodes long, which is as deep as a heap of eight can
  be, with a right spine of 1. Each insert costs one call. The depth does not matter;
  only the right spine is ever walked.
- **Twelve keys in rising order, then take the two smallest.** Each new key is the
  largest so far, so it travels down the right spine to the bottom, and the swaps in
  step 3 keep moving the bigger side to the left. The spine never grows past 3, and the
  inserts take up to three calls each.

## Pitfalls

- **Recomputing `npl` everywhere.** Only nodes on the merge path change; recomputing the
  whole tree turns an `O(log n)` merge into `O(n)`.
- **The value of an empty tree.** `npl` of an empty tree must be −1, so that a leaf gets 0
  and a node with one child keeps it on the left.
- **Forgetting the swap.** Without step 3 the right spine can grow without bound, and
  merge degrades to a walk down a list.
- **Deep recursion.** The recursion depth is the length of the two right spines, which is
  logarithmic, but an implementation that is not leftist (or a skew heap) can recurse
  `O(n)` deep.

## In practice

Leftist heaps, from Crane (1972) and popularised by Knuth, are the classic mergeable heap
of functional programming: merge only rebuilds the right spine, so a persistent version
shares everything else, and Okasaki's textbook uses them as its first example. In an
imperative program that never merges, a binary heap in an array is smaller and faster.
When merges are frequent, the skew heap drops the `npl` field and gets the same amortised
bound, and the pairing heap is usually faster still.
