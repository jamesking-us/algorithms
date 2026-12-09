## The idea

A Cartesian tree arranges an array as a binary tree with two orders at once. By value it is
a min-heap: every node is smaller than the nodes below it, so the root is the minimum of the
whole array. By position it is a search tree: everything in the left subtree comes earlier
in the array, everything in the right subtree later. An in-order walk of the tree reads the
array back, which is why, on screen, the nodes of `tree` stand from left to right in the
order of their positions in `values`.

The definition is recursive. The minimum becomes the root; the part of the array to its left
becomes the left subtree, built the same way, and the part to its right the right subtree.
Followed literally, that costs `O(n log n)` on average and `O(n²)` on sorted input. The stack
algorithm shown here builds the same tree in `O(n)`.

It adds the values from left to right. The new value is the last so far, so it must end up at
the bottom of the **right spine**: the path from the root that only ever follows right links.
The `stack` holds the positions on that spine, deepest on top, and those nodes are marked *On
the stack*. Spine nodes with a larger value cannot stay above the new node, so they are
popped (the comparison flashes the two positions in `values`). The last node popped, with
everything below it, becomes the new node's left subtree. The new node hangs as the right
child of whatever is left on top of the stack, or becomes the root if the stack is empty,
and is pushed.

In **Nine values: pops make left subtrees, pushes extend the right spine**, the value 1 at
position 4 pops 6 and 2, takes the subtree under 2 as its left child and becomes the root.
A popped node is marked *Final*: it will never gain a child again.

## Why it works

Two facts hold after each value is added. First, the tree built so far is the Cartesian
tree of the values so far. Second, the stack holds exactly its right spine, with values
rising from the root down.

When a new value arrives, it is the rightmost so far, so it belongs at the end of the right
spine, below every spine node that is smaller and above every one that is larger. Those
larger ones, and their left subtrees, lie between the smaller spine node and the new value
in the array, so they become the new node's left subtree. Their order among themselves does
not change. Everything else stays where it was.

Each position is pushed once and popped at most once, so the whole build is `O(n)`, even
though a single step can pop many nodes. **Rising values: nothing is popped, and the tree is
one right spine** and **Falling values: each new value pops everything and takes it as its
left subtree** are the two extremes. Both take linear time, and both trees are as tall as
they can be.

## Cost

| Operation | Time |
|---|---|
| Build | O(n) |
| Range minimum by walking down | O(height), up to O(n) |
| Range minimum after an LCA structure is built | O(1) |

The tree uses one node per value and the stack at most `n` positions.

## Pitfalls

- **Equal values.** Here a node is popped only when the new value is strictly smaller, so of
  two equal values the earlier one ends up above. Popping on equality is also valid but gives
  a different tree. Pick one rule and keep it everywhere.
- **Linking in the wrong order.** The popped chain must go under the new node, and the new node
  under the remaining top of the stack. Reversing the roles produces a tree that is not a heap.
- **Forgetting the root.** When every node is popped, the new node becomes the root.
- **Expecting balance.** The shape is fixed by the data. Sorted input gives a path, so a walk
  down can take `n` steps.

## In practice

The minimum of `values[lo..hi]` is the lowest common ancestor of the nodes for positions
`lo` and `hi`. Going down from the root, the first node whose position lies inside the range
is that ancestor: everything above it lies wholly to one side of the range. **Range minimum:
walk down until a node's position falls inside the range** does exactly this. Nodes outside
are *Ruled out* and the answer is marked *Answer*. The connection runs both ways, and it is
the standard route from range-minimum queries to lowest common ancestors and back, used to
get `O(n)` preprocessing with `O(1)` queries.

A treap is the Cartesian tree of its random priorities, taken in key order, so the same
stack algorithm builds a treap from sorted keys in linear time. Cartesian trees are
also used for "the largest rectangle in a histogram" and in suffix-tree constructions from
suffix arrays.
