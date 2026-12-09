## The idea

Every operation on a binary search tree costs as much as the tree is tall, and nothing in a
plain binary search tree keeps it short: fed sorted keys, it becomes a chain. An AVL tree is
a binary search tree with one more rule: **at every node, the left and the right subtree
differ in height by at most one.** After each insert it checks the rule and, where the rule
is broken, repairs the tree with a **rotation**.

A rotation lifts a child above its parent and keeps the keys in order while doing so. It
changes the two links between them, then redirects whatever pointed at the parent. On screen
it is the short run of link changes that follows the caption naming the case. The node
where the rule broke stays highlighted until the repair is finished. While the links are
changing, the picture is briefly in pieces; when the rotation is complete, every node is
back in the column it started in. Only the levels have changed, which is the same as saying
that the order of the keys has not.

## Why it works

Two invariants hold between operations: the **search-tree order** (smaller keys to the left
of every node, larger to the right) and the **balance rule** above.

An insert first adds a leaf exactly as a plain binary search tree does. That can only make
the subtrees on the path from the root to the new leaf taller, so the insert walks back up
that path, recomputing each node's height. The first node it finds with one side two levels
taller than the other is repaired, and how depends on where the new key went:

- **Left-left:** into the left subtree of the node's left child. One rotation to the right
  at the node lifts the left child to the top.
- **Right-right:** the mirror image. One rotation to the left.
- **Left-right:** into the *right* subtree of the left child. A single rotation would carry
  the tall middle subtree across unchanged and leave the node unbalanced the other way. So
  first rotate left at the child, which turns this into the left-left case, then rotate
  right at the node.
- **Right-left:** the mirror image. Rotate right at the child, then left at the node.

**Left-left** and **Left-right** start from the same five keys, as do **Right-right** and
**Right-left**; only the last key differs, so the two repairs can be compared.

A rotation keeps the search-tree order. In a rotation to the right, the keys of the left
child's right subtree lie between the child and the node; that subtree changes parent, from
the right side of the child to the left side of the node, and is still between the two.

A rotation restores the balance because it moves the tall side up a level and the short side
down a level. The repaired subtree is exactly as tall as it was before the insert, so
nothing above it is disturbed: one repair per insert is always enough.

## Cost

The balance rule limits the height of a tree of n keys to about 1.44 log₂ n, so search and
insert are O(log n) in every case. An insert walks one path down and the same path back up,
and changes a constant number of links. Each node stores its height, shown beside it as `h=`: a leaf has height 1.

**Sorted input** inserts seven keys in increasing order, the input that turns a plain binary
search tree into a chain of seven. Four rotations later the tree has three full levels, and
the search for the largest key takes three comparisons.

## Pitfalls

- **Forgetting the link from above.** A rotation changes which node is on top of a subtree.
  The parent, or `root`, must be pointed at the new top, or the lifted node is unreachable.
  It is the last change of every rotation on screen.
- **Heights in the wrong order.** After a rotation, recompute the height of the node that
  moved down first; the height of the node now above it depends on that.
- **One rotation for a two-rotation case.** It leaves the subtree unbalanced on the other
  side. The test is which side of the *child* is taller.
- **Removal is harder than insertion.** Removing a key can unbalance one node after another
  on the way up, so it may need a rotation at every level. This implementation only inserts.
- **Duplicates** need a decision. This tree ignores a key that is already present.

## In practice

The AVL tree, published by Adelson-Velsky and Landis in 1962, was the first binary search
tree to rebalance itself. It is more strictly balanced than a red-black tree, so searches
visit slightly fewer nodes, but it does more rebalancing work when keys are inserted and
removed. General-purpose libraries mostly choose red-black trees: `std::map`, Java's
`TreeMap` and C#'s `SortedDictionary` are examples. An AVL tree is a good fit when searches
far outnumber changes.
