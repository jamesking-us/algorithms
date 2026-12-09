## The idea

A binary search tree built from keys in random order is shallow: a search in it takes
about 1.4 log₂ n steps on average. Built from sorted keys it is a chain. The keys rarely arrive in random order,
but the tree can behave as if they had.

A treap gives every node a second number, a **priority**, drawn at random when the node is
created and shown beside it as `p=`. The tree then keeps two orders at once:

- by **key** it is a binary search tree: smaller keys to the left, larger to the right;
- by **priority** it is a heap: no node has a higher priority than its parent.

The name is tree plus heap. To **insert**, add the key as a leaf exactly as a plain binary
search tree does, then compare its priority with its parent's. While the new node has the
higher priority, rotate it up one level. To **delete**, do the reverse: rotate the node
down, each time lifting the child with the higher priority, until it is a leaf, and cut
the leaf off.

In **A mixed build: each new leaf rotates up past lower priorities**, key 40 arrives with
priority 83 as a leaf three levels down. It passes 30, then 20, then 50, turning left,
left and right, and stops under 60, whose priority is 93.

## Why it works

A rotation lifts a child over its parent and keeps the search-tree order. So after the
leaf is added the key order is never broken, and each rotation moves the one place where
the heap order is broken a level up, until it is gone. Deleting works the same way in the
other direction: lifting the child with the higher priority puts the right node on top of
the other child, so the heap order holds everywhere except at the node being pushed down,
and a leaf can be removed without breaking anything.

Why the result is shallow: with distinct priorities there is **exactly one** tree that
satisfies both orders. The node with the highest priority must be the root; the smaller
keys must form its left subtree and the larger its right; and the same holds inside each
subtree. That is precisely the tree a plain binary search tree becomes when the keys are
inserted in order of decreasing priority. The priorities are random, so this is a tree
built from keys in random order, no matter what order they really came in.

**Sorted keys, random priorities: four levels, not a chain of nine** inserts 10 to 90 in
increasing order, the worst input for a plain binary search tree. The tree ends four
levels tall, the least nine keys can have. Watch 70: it arrives at the bottom with
priority 62 and rotates up three times to become the root.

## Cost

| Operation | Expected | Worst case |
|---|---|---|
| Search | O(log n) | O(n) |
| Insert | O(log n), fewer than 2 rotations | O(n) |
| Delete | O(log n), fewer than 2 rotations | O(n) |

Space is O(n): one priority for each node. The `height` in the variables panel is the
number of levels after each operation.

*Expected* is an average over the random priorities, not over inputs. No sequence of keys
is bad; only an unlucky draw is. **An unlucky seed: priorities that rise with the keys
make a chain** uses the same nine sorted keys with another seed. The last four keys draw
66, 68, 74 and 98, each higher than everything before it, so each becomes the new root
and the tree is eight levels tall. With nine keys that happens now and then. With a
million it does not: the chance that a treap is more than a few times deeper than log₂ n
falls off very quickly as n grows.

## Pitfalls

- **Priorities that depend on the keys or on arrival order.** Then the tree's shape
  depends on the input again. They must be random, and where an adversary chooses the
  keys, unpredictable.
- **Too few distinct priorities.** Here they are below 100 so that they fit beside a node,
  and ties happen. A tie is harmless in itself, since the heap order allows equal
  priorities, but many ties mean long runs with no rotation. Real implementations draw 32
  or 64 bits.
- **Lifting the wrong child on delete.** It must be the one with the higher priority, or
  the heap order breaks between the two children. **Delete: rotate the node down to a
  leaf, then cut it off** removes the root, 40: its children have priorities 46 and 77, so
  60 comes up; then 46 against 29, so 30 comes up; then its only child.
- **Forgetting the link from above.** A rotation changes which node is on top of a
  subtree; the parent, or `root`, must be pointed at it. It is the last change of every
  rotation on screen.
- **Assuming a worst-case bound.** The guarantee is probabilistic: a single operation can
  be slow, and nothing repairs an unlucky shape afterwards.

## In practice

Seidel and Aragon described the treap in 1989. It gives the expected performance of a
balanced tree with far less code than a red-black tree and no cases to memorise: one
rotation routine and two loops. Its real strength is that **split** (cut the tree in two
at a key) and **join** (merge two trees where every key of one is below every key of the
other) are a few lines each and also take O(log n) expected time, and everything else,
including union and intersection of whole sets, can be built from them. That makes treaps
a common choice for ordered sets with bulk operations, for persistent versions that share
structure between old and new trees, and, with positions in place of keys, for sequences
that must be cut and spliced.

The priority need not be stored: it can be a hash of the key, which also makes the shape
of the tree a function of its contents alone. A skip list uses the same idea, random
choices instead of balancing rules, on a linked list.
