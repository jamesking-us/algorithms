## The idea

A binary search tree puts one key in each node, so a million keys need about twenty
levels. If each node sits in a different block of a disk, a search costs twenty disk
reads. A B-tree makes the tree short by making its nodes wide: each node holds many keys
in sorted order, and between and around them it has links to children.

A B-tree of **order m** obeys these rules:

1. A node holds at most m − 1 keys, in increasing order.
2. A node that is not a leaf has one more child than it has keys. Child i holds exactly
   the keys that lie between key i − 1 and key i of its parent.
3. Every node except the root is at least about half full.
4. Every leaf is at the same depth.

On screen a node is a box with a cell for each key, and a link leaves from each gap
between keys. To search, read the keys of a node from the left until you find the key or
pass the place where it would be, and follow the link that leaves from that gap. The last
steps of **Order 5, seventeen keys in increasing order** search for 130: three nodes are
read for seventeen keys.

## Inserting

A new key always goes into a **leaf**, the one that the search for it ends in. If the
leaf still has at most m − 1 keys afterwards, that is all.

If it now has m keys, it is one too many, and the node **splits**: the middle key moves
up into the parent, the keys before it stay, and the keys after it move to a new node
beside it. The parent has gained a key and a child, so it may now be too full and split
in turn, and so on up the path.

When the root splits there is no parent, so a new root is made holding just the middle
key. This is the only way the tree gets taller, and it adds a level at the **top**: every
leaf gets one step deeper at the same moment, which is why rule 4 can never be broken.
An ordinary search tree grows downwards at one leaf, and that is exactly how it loses its
balance.

In **Order 3 (a 2-3 tree), keys in increasing order**, the worst order for an ordinary
search tree, watch the third key cause the first split and the seventh key cause two
splits in a row and a new root.

## Why it works

Rule 2 holds after a split because the middle key separates the two halves: everything
left in the old node is smaller than it and everything in the new node is larger, and
the parent places it between the links to the two. Rule 3 holds because m keys minus the
middle one leaves two halves of about (m − 1) / 2 keys. Rule 4 holds because a split
makes a sibling at the same depth, and only a root split changes any depth.

Since every node but the root has at least about m / 2 children, a tree with n keys has
height at most about log n to the base m / 2. With m = 200, a billion keys fit in five
levels.

## Cost

| Operation | Nodes read | Work inside nodes |
|---|---|---|
| Search | O(log_m n) | O(log m) each with binary search |
| Insert | O(log_m n) | O(m) each, to shift keys or split |

Multiplied out, the number of key comparisons is O(log n), the same as a balanced binary
tree. The advantage is in the first column. When a node is a disk block or a run of cache
lines, reading a node is the expensive step and the comparisons inside it are nearly
free, so the order is chosen to make a node fill one block.

A split writes three nodes, and an insert causes at most one split for each level. Taken
over many inserts, splits are rare: fewer than one for each insert on average.

## Pitfalls

- **Two meanings of "order".** Here order m is the most children a node may have. Some
  books (Cormen and others) use a minimum degree t, with at most 2t − 1 keys and 2t
  children. Check which before comparing notes.
- **Inserting into an inner node.** New keys only ever enter leaves. Inner nodes gain
  keys only from splits below them.
- **Moving the wrong key up when m is even.** With an even number of keys there are two
  middles. Either works if it is used consistently; this code takes the lower one.
- **Forgetting the children.** When an inner node splits, its children are divided along
  with its keys: the new node takes the ones after the middle key.
- **Linear search in a wide node.** It is fine for the small orders shown here and wrong
  for a real node of hundreds of keys.
- **Deletion.** Removing a key can leave a node less than half full, which is repaired by
  borrowing a key from a sibling or merging with it. It is longer than insertion and not
  shown here.

## In practice

B-trees and their variants are the standard index of databases and file systems:
PostgreSQL, MySQL's InnoDB, SQLite, NTFS, APFS and ext4 directory indexes all use one.
Most use the B+ tree, in which the values live only in the leaves, the inner nodes hold
copies of keys as signposts, and the leaves are linked in a chain so that a range query
reads along the bottom. In memory, B-trees with nodes of a few cache lines often beat
binary trees for the same reason they win on disk; Rust's standard `BTreeMap` is one.
The 2-3 tree (order 3) and the 2-3-4 tree (order 4) are small B-trees used mostly for
teaching, and a red-black tree is a 2-3-4 tree drawn with binary nodes.
