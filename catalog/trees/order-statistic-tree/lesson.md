## The idea

A binary search tree can say whether a key is present. It cannot, by itself, say which key
is the fifth smallest, or how many keys are smaller than 42, without visiting them one by
one. An order statistic tree adds one number to every node, the size of its subtree, and
both questions become a single walk from the root.

On screen, each node of `tree` shows its key, and beside it `s=`, the number of keys in its
subtree, itself included. The root's size is the number of keys in the tree. Only the size of
a node's left child is ever needed: it is the number of keys in the subtree that are smaller
than the node's own key.

**Select** finds the `k`-th smallest key, counting from 1. At a node whose left subtree holds
`s` keys there are three cases:

- `k <= s`: the key is in the left subtree. The node is marked *Larger*, and the walk goes left
  with the same `k`.
- `k = s + 1`: this node is the answer.
- `k > s + 1`: the left subtree and the node are all smaller than the answer. They are marked
  *Counted as smaller*, `k` drops by `s + 1`, and the walk goes right.

In **Select the 1st, 5th and 8th smallest keys**, the root 50 has four keys on its left, so
it is itself the 5th smallest, and the walk for `k = 5` stops at once.

**Rank** runs the same walk in reverse. It looks for a key and counts the keys known to be
smaller, `smaller` on screen: each time the walk goes right, the left subtree and the node
are added. The rank is `smaller + 1`. In **Rank: count the smaller keys on the way down, for
keys stored and not**, 65 is not stored, but the walk still ends knowing that six keys are
smaller, so 65 would be the 7th.

**Insert** is the ordinary binary-search-tree insert, then one more step: every node on the
path from the root to the new leaf now has one more key below it, and its `s=` goes up by
one. **Insert nine keys: every node on the path gains one** shows the sizes growing from the
leaves' parents up to the root.

## Why it works

The invariant is `size(node) = size(node.left) + 1 + size(node.right)` at every node. An
insertion adds one key to exactly the subtrees of the nodes on its path, so adding one to each
of them keeps it true, and nothing else changes.

Select is correct because of the search-tree order. In the subtree of a node, the keys in
order are: the left subtree, the node, the right subtree. If the `k`-th key is not in the
first `s + 1`, it is the `(k - s - 1)`-th key of the right subtree. Rank adds up the same
quantities while walking the search path of the key.

## Cost

| Operation | Time |
|---|---|
| Insert | O(height) |
| Select | O(height) |
| Rank | O(height) |
| Space | one integer per node |

The height depends on the order of insertion. This tree is not rebalanced, so **Rising keys
make a chain: selecting walks the whole spine** has height 7 and the select walks six nodes.
With a balanced tree underneath, such as red-black, AVL or a treap, every operation is
`O(log n)`.

## Pitfalls

- **Counting from 0 or from 1.** Here both select and rank count from 1. Mixing conventions
  gives answers that are off by one only some of the time.
- **Forgetting to update sizes.** Every structural change must repair the sizes: insertion and
  deletion on the path, and in a balanced tree every rotation, which changes the sizes of the
  two nodes it turns.
- **Duplicates.** Adding sizes on the way down before knowing whether the key is already there
  counts a duplicate that is never stored. Here the sizes change only after the new leaf is
  attached.
- **Absent keys.** Rank of a key that is not stored is still well defined, as the position it
  would take. Decide whether that is what the caller wants.
- **Asking past the end.** Select of `k` above the number of keys must be refused, not walked.

## In practice

Order statistic trees answer "what is the median", "what is the 95th percentile", and "how
many values are below x" on data that changes. They appear in leaderboards, in counting
inversions, and in sweep-line algorithms. A Fenwick tree over value ranks does the same job
when the set of possible keys is known in advance.

C++ offers one in GNU's policy-based data structures, `__gnu_pbds::tree` with
`tree_order_statistics_node_update`, which provides `find_by_order` (select, from 0) and
`order_of_key` (the number of smaller keys). Java's `TreeSet` and C#'s `SortedSet` have no
rank or select; Python's standard library has no balanced tree at all, and the third-party
`sortedcontainers` package is the usual substitute.
