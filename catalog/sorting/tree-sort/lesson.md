## The idea

Build a binary search tree out of the values, then read the tree back in order. The array
`a` is at the top of the stage and the tree grows below it.

In the first phase the pointer `next` moves along the array. Each value is inserted as a new
leaf: starting at the root, it goes left of every node whose value is larger and right of
every other node, until there is an empty place. The tag `cur` shows the node being compared
with. Values already in the tree turn blue in the array.

In the second phase an in-order walk visits the left subtree of a node, then the node, then
its right subtree. Each node visited writes its value into the next slot of `a`, and both the
node and the slot turn green. The slots fill from left to right, smallest value first.

## Why it works

The search tree keeps one rule: everything in a node's left subtree is smaller than the node,
and everything in its right subtree is at least as large. An in-order walk lists a node's left
subtree before the node and its right subtree after, so by induction on the size of the
subtree it lists every subtree in increasing order, the whole tree included.

Equal values go to the right, so a value inserted later is walked later. That makes the sort
**stable**. In **Repeated values** each 42 lands in the right subtree of the 42s before it,
so the walk reaches the three of them in the order they arrived.

## Cost

An insertion compares the new value with one node on each level it passes. In a tree of
height `h` that is at most `h - 1` comparisons, so building the tree costs `O(n h)` and the
walk `O(n)`. The Operations panel counts each comparison as a read of a node.

- **Middle values first** builds a perfectly balanced tree of four levels: 34 comparisons for
  15 values, about `n log₂ n`.
- **Already sorted** builds a tree that is one long path down to the right. The `k`-th value
  passes all `k - 1` before it: 28 comparisons for only 8 values, which is `n(n-1)/2`, the
  quadratic worst case. Reversed input is just as bad, leaning left.
- **Random, 12 values** lands in between, with 26 comparisons.

The tree costs a node per value, with two links each: `O(n)` extra memory, far more than an
in-place sort.

## Pitfalls

- **Sorted or nearly sorted input.** A plain search tree degrades to a list. Insert in random
  order, or use a self-balancing tree (AVL, red-black), which keeps the height at
  `O(log n)` and the sort at `O(n log n)` for every input.
- **Dropping duplicates.** A search tree used as a set refuses a key it already holds. A sort
  must keep every copy: send equal keys consistently to one side, or keep a count per node.
- **Deep recursion.** The in-order walk recurses once per level. On a degenerate tree of a
  million values that overflows the call stack; walk with an explicit stack instead.

## In practice

Nobody calls tree sort on an array: quicksort, merge sort and Timsort are faster and need no
nodes. But the idea is everywhere. An ordered map or set (C++ `std::map`, Java `TreeMap`,
.NET `SortedDictionary`) is a balanced search tree, and iterating over it is exactly the
in-order walk shown here. Inserting `n` keys and iterating is tree sort, and it pays off when
the keys arrive one at a time and must stay sorted between arrivals.
