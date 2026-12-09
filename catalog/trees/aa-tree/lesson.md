## The idea

An AA tree (Arne Andersson, 1993) is a balanced binary search tree with a much shorter
insert than a red-black tree. Every node has a **level**, shown in its note as `L1`,
`L2`, …, and the levels obey four rules:

1. A leaf is on level 1.
2. A left child is exactly one level below its parent.
3. A right child is on its parent's level or one below.
4. A right grandchild is strictly below its grandparent: two right links in a row cannot
   both stay on one level.

A right child on its parent's level is a *horizontal* link; on screen such a child is
painted red, and every other node black. Rules 2 and 4 say that horizontal links go only
to the right and never two in a row.

**Insert** puts the new key in a new leaf on level 1, as in an ordinary search tree, and
then walks back up the path, the pointer `cur` marking each node, and repairs every node
with two operations:

- **Skew:** if the left child is on the node's level, rotate right. The horizontal link
  now points to the right, as rule 2 requires.
- **Split:** if the right child and the right grandchild are both on the node's level,
  rotate left and lift the middle node one level. Two horizontal links in a row become a
  node one level higher with a child on each side.

The notes say which operation runs and on which nodes. A skew can create two horizontal
links in a row, which the split then fixes, so skew always runs first.

## Why it works

Read every node together with its red right child as one node: an AA tree is then a 2-3
tree, with a black node alone being a 2-node and a black node with a red right child a
3-node. Its levels are the levels of the 2-3 tree, counted from the leaves. Two red links
in a row would be a 4-node, and a split is exactly the 2-3 split: the middle key moves up
a level, between the other two. A skew is not a 2-3 operation at all. It only changes how
a 3-node is drawn, so that the red link always leans right.

That is also the relation to red-black trees. A red-black tree encodes 2-3-4 trees and
lets a red link lean either way, which gives many cases to handle. An AA tree allows only
3-nodes leaning right, so two rotations cover every case. The **Eleven keys in mixed
order, a repeated key, and two searches** input inserts the same keys as the 2-3 tree's
input of that name: the five splits here are the five splits there, in the same order,
on the same keys.

## Cost

A node on level `k` has at least `2^k − 1` nodes below it and including it, so the root's
level is at most `log₂(n + 1)`. A path from the root drops a level at least every second
step, so the height is at most `2 log₂(n + 1)`. Search, insert and delete are `O(log n)`;
skew and split are `O(1)` each and run once per node on the path.

- **Ten keys in rising order: only splits.** Every new key goes to the far right, so the
  links are already right-leaning and no skew is needed. Each time three nodes form a row
  of horizontal links, a split lifts the middle one; the seventh key, 70, splits twice, as
  in a 2-3 tree.
- **Ten keys in falling order: a skew at every insert, a split at every other one.** Every
  new key arrives as a left child on its parent's level, the opposite of what rule 2
  allows, so every insert starts with a skew. On every second insert the skew makes two
  horizontal links in a row, and a split follows; when the split lifts a node beside its
  new parent on the left, a second skew follows on the level above.
- **Eleven keys in mixed order, a repeated key, and two searches** has both kinds. The
  repeated 30 is found on the way down and nothing changes; 35 is found and 65 is not.

## Pitfalls

- **Wrong order of the repairs.** At each node, skew first, then split; splitting first
  can leave a left horizontal link behind.
- **Forgetting to lift the level.** A split must raise the middle node's level; without
  that, the tree stays a list.
- **Using the old subtree after a rotation.** Skew and split return a new subtree root,
  which must be linked back into the parent; the recursive form `node = split(skew(node))`
  does this for free.
- **Deletion.** Removing a node can lower levels along the path, and repairing it takes up
  to three skews and two splits per node. It is still short, but it is easy to get the
  order wrong.

## In practice

AA trees are used where a balanced search tree is needed and code size matters more than
the last few percent of speed: they appear in teaching, in embedded code, and as the
balanced tree in several small libraries. They do somewhat more rotations than red-black
trees, because every 3-node must lean the same way, so standard libraries usually choose
red-black trees instead. Sedgewick's left-leaning red-black trees (2008) take the same
approach with the red links leaning left.
