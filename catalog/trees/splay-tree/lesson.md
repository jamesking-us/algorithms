## The idea

An AVL tree or a red-black tree stores something extra in every node, a height or a
colour, and uses it to keep the tree balanced at all times. A splay tree stores nothing
extra and promises less: it does not keep the tree balanced, it only makes sure that a
long sequence of operations is cheap in total.

It has one rule. **Whatever node an operation reaches, rotate it all the way up to the
root.** That is *splaying* the node. A search splays the key it found, or the last node it
saw if the key is not there. An insert adds a leaf and splays it. On screen the `cur` tag
stays on the node being splayed, and the caption names each step.

The node does not go up one rotation at a time. It goes up two levels at a time, and how
depends on the node, its parent and its grandparent:

- **Zig-zig:** the node and its parent are both left children, or both right children.
  Rotate at the *grandparent* first, then at the parent.
- **Zig-zag:** one is a left child and the other a right child. Rotate at the parent, then
  at the grandparent; the node comes up between the two.
- **Zig:** the parent is the root, so there is no grandparent. One rotation. This happens
  at most once, at the end.

**Zig-zag: an inside grandchild is rotated twice, in opposite directions** shows all three
in a tree of five keys, and then a search for 25, which is not there: the walk ends at 20,
and 20 is splayed instead.

## Why it works

Every step is made of ordinary rotations, and a rotation keeps the search-tree order, so
the tree stays a correct binary search tree throughout.

The order of the two rotations in a zig-zig is the whole trick. Rotating at the parent
first and then at the grandparent would also bring the node up two levels, and repeating
that is the simpler "rotate to root" rule. But it leaves the rest of the path as deep as
it was: touch the keys of a chain in order and every one of them costs a full walk.
Rotating at the grandparent first folds the path instead. After a splay, every node that
was on the path is at about half its former depth.

**Zig-zig: walking a chain of eight folds it to half its depth** shows it. Eight keys are
inserted in increasing order; each new key is larger than the root and becomes the new
root, so the tree is a chain eight levels tall. Searching for 10 walks seven links, the
`depth` in the variables panel. Three zig-zigs and a zig later 10 is the root and `height`
is 6. A search for 30, now the deepest key, takes it to 4. The expensive search paid for
itself by shortening the path for whoever comes next.

That is the argument in general. Give every node a rank, the logarithm of the size of its
subtree, and call the sum of all ranks the potential of the tree. A deep, stringy tree has
a high potential. A splay that walks a long path lowers the potential by nearly as much as
it cost, and a splay on a short path can raise it only a little. Added up, any sequence of
m operations on a tree that never holds more than n keys costs O((m + n) log n).

## Cost

| Operation | Amortized | Worst case, one operation |
|---|---|---|
| Search | O(log n) | O(n) |
| Insert | O(log n) | O(n) |
| Delete | O(log n) | O(n) |

Space is O(n), with nothing stored beside the key and the two links.

*Amortized* means averaged over a sequence, with no assumption about the input: a single
operation can take n steps, but then the ones after it are cheap. There is no randomness
involved.

The tree also adapts to how it is used. In **The same three keys again and again: they
stay near the root**, seven keys are inserted and then only 10, 20 and 30 are asked for.
The first search for 20 walks five links and the first for 30 walks three; every search
after that walks one or two. A key used recently is near the top, and the cost of reaching
a key depends on how many other keys were used since it was last touched, not on how many
are in the tree. A balanced tree cannot do that: it gives every key the same log n.

## Pitfalls

- **Zig-zig in the wrong order.** Parent first, then grandparent, is rotate-to-root. It
  looks the same on a three-node example and loses the guarantee.
- **Not splaying on a miss.** An unsuccessful search must splay the last node it saw.
  Otherwise the same deep miss can be repeated at full cost for ever.
- **Reading changes the tree.** A search rewrites links, so two threads cannot search at
  once without a lock, and every search dirties memory. This is the main practical cost.
- **A single slow operation.** If each operation has a deadline, amortized bounds are not
  enough; use a tree that is balanced in the worst case.
- **Recursion on a chain.** A splay tree can be a chain n levels deep, as the first input
  shows. Code that recurses down it can run out of stack; this implementation keeps the
  path in a list.
- **Deleting.** **Delete: splay the key to the root, cut it out, join the two subtrees**
  removes 40: once it is the root, the largest key of its left subtree is splayed to the
  top of that subtree. That key has no right child, so the right subtree hangs there. If
  the key is not found, as with 45, the tree is splayed anyway.

## In practice

Sleator and Tarjan published the splay tree in 1985. It is the tree to reach for when
access is skewed: caches, symbol tables, the "recently used" end of almost anything. The
Windows NT kernel has used splay trees in its virtual memory, networking and file system
code, GCC ships one in its support library, and the link-cut tree, a structure for dynamic
forests used in network flow algorithms, is built from them. Because a splay brings any key to the
root, splitting a tree in two at a key and joining two trees are a few lines each, which is
how delete is done here.

Where the pattern of use is uniform, or where readers must not block each other, a
red-black tree or a B-tree is the better choice.
