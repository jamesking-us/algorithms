## The idea

A pairing heap is a single heap-ordered tree in which a node can have any number of
children. It does almost no work when values arrive and postpones the tidying to
delete-min.

Everything is built on **meld**, which joins two trees in one comparison: the root with
the larger key becomes the *first* child of the other root. On screen, the heap hangs
below a head node, `H`, and the pointer `root` marks its top.

- **Insert** makes a one-node tree and melds it with the root. For a moment both trees
  hang below `H`, then one becomes a child of the other.
- **Decrease-key** lowers a node's key. If the node is the root, or still no smaller than
  its parent, nothing else changes. Otherwise the node is cut from its parent, together
  with its subtree, and melded with the root.
- **Delete-min** removes the root. Its children are now separate trees, shown below `H`,
  and they are combined in **two passes**:
  1. *First pass, left to right:* meld the first two trees, then the next two, and so on.
     The pointers `a` and `b` mark each pair. With an odd number, the last tree is left
     alone.
  2. *Second pass, right to left:* meld the last tree into the one before it, and that
     result into the one before, until a single tree remains.

## Why it works

Meld keeps the heap order, because the smaller root stays on top and the other tree is
already ordered below its own root. Cutting a subtree out never breaks the order inside
it, and the cut node is then melded like any other tree. After a delete-min every former
child of the root has been melded, so the new root is the smallest of their roots, which
is the smallest key left.

The two passes are what make the heap fast. A naive delete-min that melds the `k`
children one after another, left to right, can leave the new root with `k − 1` children,
and a sequence of such delete-mins costs `Θ(n)` each. Pairing first halves the number of
trees, and the right-to-left pass then puts the winners of the pairs under one root in a
way that keeps the root's degree, and thus the next delete-min, small on average.
Fredman, Sedgewick, Sleator and Tarjan proved the `O(log n)` amortised bound with a
potential based on the sizes of the subtrees, in the same style as for splay trees.

## Cost

- Insert and meld: `O(1)`, one comparison.
- Find-min: `O(1)`, it is the root.
- Delete-min: `O(log n)` amortised; a single one costs as many melds as the root has
  children, which can be `n − 1`.
- Decrease-key: `O(1)` work, but its amortised cost is known to lie between
  `Ω(log log n)` and `O(2^(2·√(log log n)))`; the exact bound is still open.

The inputs:

- **Twelve inserts, then two delete-mins: pair the subtrees, then combine them from the
  right.** After the inserts, 9 is the root and has eight children: the tree under 14,
  which collected the three values before it, and the seven values that came after 9.
  The first delete-min pairs the eight subtrees into four and combines the four into one,
  with 14 on top. The second one pairs seven subtrees into four.
- **Decrease-key cuts a subtree out and melds it with the root.** After the first
  delete-min, 46 is decreased to 15 and cut from its parent 29, and 60 is decreased to 4,
  which is smaller than the root, so after the cut it becomes the new root. Deleting 4
  needs no pairing, because 4 has a single child; deleting 7 then pairs eight subtrees.
- **Keys in rising order all become children of the root: one delete-min tidies them.**
  Each insert loses to 10 and becomes its first child, so the tree is a root with eight
  leaves, as flat as it can be. The first delete-min pairs them into four trees and
  combines those; the second has only four children left to pair into two.

## Pitfalls

- **One pass only.** Melding the children left to right in a single pass looks equivalent
  but loses the amortised bound; so does doing the second pass left to right.
- **Cutting without a parent link.** Decrease-key must find the node's parent to remove
  the node from its child list. Real implementations store each node's leftmost child and
  its next sibling, plus a link back to the previous sibling or parent, which makes the
  cut `O(1)`.
- **Losing track of nodes.** Decrease-key is given a handle to a node, not a key; looking
  the key up in the heap costs `O(n)`.
- **Deep recursion.** A recursive second pass over `n − 1` children can overflow the
  stack; do it with a loop.

## In practice

Pairing heaps (1986) were designed as a simple substitute for Fibonacci heaps, and in
benchmarks they usually beat them, and often binary heaps, when decrease-key and meld are
frequent, as in Dijkstra's and Prim's algorithms on large graphs. They need no ranks or
marks, only two or three links per node. GNU's `libstdc++` policy-based data structures
and Boost.Heap both offer a pairing heap, and it is a common choice for a mergeable
priority queue in functional languages.
