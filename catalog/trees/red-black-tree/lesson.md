## The idea

A binary search tree is fast only while it is shallow. A red-black tree keeps itself
shallow with one extra bit in each node, a colour, and three rules:

1. Every node is red or black, and the root is black.
2. A red node never has a red child.
3. Every path from the root down to an empty place passes the same number of black nodes.

Rule 3 says that, counting black nodes only, the tree is perfectly balanced. Rule 2 says
that red nodes can pad a path but never two in a row. So the longest path, which
alternates black and red, is at most twice as long as the shortest, which is all black.
That is all the balance the tree promises, and it is enough: with n keys the height is at
most 2 log₂(n + 1).

Searching ignores the colours entirely. They matter only when the tree changes.

## Inserting

A new key goes where any binary search tree would put it, as a leaf, and the leaf is
coloured **red**. Red is the safe choice: it adds no black node to any path, so rule 3
still holds. The only thing that can be wrong is rule 2, when the new node's parent is
red as well. Call the parent's sibling the **uncle**. The grandparent must be black,
because the parent is red and the tree was valid a moment ago.

**The uncle is red** (input *Red uncle*). Colour the parent and the uncle black and the
grandparent red. Every path through the grandparent still passes the same number of black
nodes, so rule 3 holds, and the two reds in a row are gone. But the grandparent is now
red and its own parent might be too, so repeat from there, two levels up. No link changes.

**The uncle is black, and the node is on the outside** (input *Black uncle, outside*):
the node, its parent and its grandparent lie in a straight line. Rotate the grandparent
down on the other side, so that the parent takes its place, then colour the parent black
and the old grandparent red. The subtree has a black top with two red children, the black
counts are as before, and nothing above needs to change. The repair is finished.

**The uncle is black, and the node is on the inside** (input *Black uncle, inside*): the
three form a zigzag. One rotation at the parent straightens it into the outside case,
with the node and its parent having swapped roles. Then proceed as above.

If the recolouring reaches the root and leaves it red, colour it black. That adds one
black node to every path at once, which is the only way the tree's black height grows.

On screen, red and black nodes are filled with their colours, and an outline shows what
the algorithm is looking at. In **Ten keys in increasing order** an ordinary search tree
would become a chain ten nodes deep; watch recolourings and left rotations keep this one
to five levels.

## Why it works

Each case restores rule 2 locally and keeps rule 3 everywhere, which you can check by
counting the black nodes on the paths through the three or four nodes involved before and
after. The red-uncle case may leave a new violation, but strictly higher in the tree, so
it can repeat at most once for every two levels. The black-uncle cases end the repair. So
an insert does O(log n) recolourings and at most **two rotations**.

For the height bound: if every path from the root passes b black nodes, the tree holds at
least 2ᵇ − 1 nodes (the all-black top part is a complete tree), so b ≤ log₂(n + 1), and
by rule 2 no path is longer than 2b.

## Cost

| Operation | Time | Rotations |
|---|---|---|
| Search | O(log n) | none |
| Insert | O(log n) | at most 2 |
| Delete | O(log n) | at most 3 |

Space is O(n), with one bit of colour for each node.

Compared with an AVL tree, a red-black tree is allowed to be less
balanced (height up to about 2 log₂ n against 1.44 log₂ n), so searches may take a few
more steps. In exchange a change needs only a constant number of rotations, which is why
red-black trees are preferred where inserts and deletes are frequent.

## Pitfalls

- **Colouring a new node black.** That breaks rule 3 on one path, which is much harder to
  repair than two reds in a row.
- **Forgetting that an empty place counts as black.** A missing uncle is a black uncle,
  and leads to a rotation, not a recolouring.
- **Testing the cases in the wrong order.** The uncle's colour comes first. Inside or
  outside matters only when the uncle is black.
- **Forgetting the link from above.** After a rotation the subtree has a new top node.
  The node above it, or the root pointer, must be updated.
- **Forgetting to blacken the root** after recolouring reaches it.
- **Assuming deletion is the mirror image.** It is not: deleting a black node leaves a
  path one black short, and repairing that has its own, longer, set of cases. This topic
  shows insertion and search only.

## In practice

This is the tree behind most ordered maps and sets in standard libraries: `std::map` and
`std::set` in the usual C++ libraries, `TreeMap` and `TreeSet` in Java, `SortedDictionary`
and `SortedSet` in .NET. Java's `HashMap` turns a bucket with many collisions into a
red-black tree, and the Linux kernel uses red-black trees for memory regions and timers.
The structure is a binary encoding of a 2-3-4 tree, a small B-tree whose
nodes hold up to three keys: a black node together with its red children is one such
node, recolouring is a node splitting, and the black height is the B-tree's height. Seen
that way the three rules are no longer arbitrary. Left-leaning red-black trees restrict
the shape further to shorten the code, at the cost of more rotations.
