## The idea

A binary search tree stores keys in nodes with up to two children, and keeps one rule
everywhere: every key in a node's **left** subtree is smaller than the node's key, and every
key in its **right** subtree is larger.

The picture places each node in its own column, so reading the tree from left to right
gives the keys in increasing order. That is the rule made visible.

## Why it works

**Search** starts at the root and compares. If the key is smaller, it can only be in the
left subtree, so the whole right subtree is discarded; if larger, the reverse. Each
comparison moves one level down.

**Insert** is a search that fails: it walks down to the empty spot where the key would have
been found and hangs a new node there. The rule still holds because the walk took exactly
the turns the rule requires.

**Remove** has three cases, shown in order by the **Remove** input:

- **A leaf** is simply unlinked.
- **A node with one child** is replaced by that child. Everything below the child was
  already on the correct side of the parent.
- **A node with two children** cannot just disappear. Its key is replaced by its
  **successor**, the next larger key, which is the leftmost node of the right subtree. The
  successor has no left child, so removing it is one of the two easy cases.

## Cost

Every operation walks one path from the root, so it costs O(h) where h is the height of the
tree. A well-balanced tree of n keys has height about log₂ n. Nothing in these operations
keeps the tree balanced, though: load **Sorted input** and the tree becomes a linked list of
height n, with O(n) operations.

## Pitfalls

- **Sorted or nearly sorted input** is the worst case, and it is common in real data.
- **Duplicates** need a decision. This tree ignores a key that is already present.
- **Removing the root** changes which node is the root; code that updates only a parent's
  link misses it.
- **Recursion depth.** A recursive version on a degenerate tree can overflow the call stack;
  the loops used here cannot.

## In practice

Plain binary search trees are a teaching structure. Libraries use self-balancing versions
that guarantee O(log n): `std::map` and `std::set`, Java's `TreeMap` and C#'s
`SortedDictionary` are red-black trees. Databases use B-trees, which apply the same ordering
idea to wide nodes that match disk pages.
