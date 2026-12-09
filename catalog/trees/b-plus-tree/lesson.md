## The idea

A B-tree keeps keys in every node. A B+ tree makes one change to that, and the change is
what almost every database index is built on: **all the keys live in the leaves.** The
nodes above the leaves hold only **separators**, copies of keys whose one job is to say
which way to go. And the leaves are **linked** from left to right, so that the whole set
of keys can be read in order without going back up the tree.

A B+ tree of **order m** obeys these rules:

1. A leaf holds at most m − 1 keys in increasing order, and a link to the next leaf.
2. An internal node holds at most m − 1 separators and one more child than separators.
   Child i holds the keys from separator i − 1 up to, but not including, separator i: a
   key equal to a separator is found to its **right**.
3. Every node except the root is at least half full.
4. Every leaf is at the same depth.

On screen a node is a box with a cell for each key. Links to children leave from the gaps
between the cells, and the short link between two neighbouring boxes on the bottom row is
the chain of leaves.

A search therefore always ends in a leaf. In **Point lookups: a key that is also a
separator, a key that is not, a miss** the first search is for 40, which is in the root.
Finding it there proves nothing: a separator is a signpost, and it can stay behind after
its key has been deleted. The search goes on to the leaf on its right and finds 40 there.

## Inserting

A new key goes into the leaf where a search for it ends. If the leaf still has at most
m − 1 keys, that is all. If it has m, it splits, and the two kinds of node split
differently.

A **leaf** keeps its lower half and hands the upper half to a new leaf on its right. The
first key of the new leaf is **copied** up as a separator: it must stay in the leaf,
because that is where keys live. The new leaf is also linked into the chain. In **Order 4:
a full leaf splits and its first key is copied up**, the fourth key fills the only leaf;
30 and 40 move to a new leaf, and a new root holds a copy of 30. The key 30 is now on
screen twice.

An **internal node** that receives one separator too many splits like a B-tree node: the
middle separator **moves** up and appears in neither half, because a separator is not
data and one copy on the path is enough. In **Order 3, rising keys: an internal node
splits and its middle separator moves up**, inserting 50 splits a leaf, which gives the
root a third separator. The root splits: 30 goes up to a new root and is gone from both
halves, which keep 20 and 40.

During a split the picture changes in the order the code does it: the new node appears,
the node above learns about it, and only then is the old node cut down. For a moment the
moved keys are in both.

## Why it works

Two invariants hold between operations. The **search invariant**: everything under child
i of a node lies between the separators on either side of it. A split puts a separator
between the two halves that is not greater than anything in the right half and is greater
than everything in the left, so the invariant survives. The **chain invariant**: following
the leaf links from the leftmost leaf visits every leaf once, in key order. A split
inserts the new leaf into the chain directly after the leaf it came from, which is where
its keys belong.

As in a B-tree, the tree only grows at the top, when the root splits, so every leaf stays
at the same depth.

Together the two invariants give the operation this structure exists for. **Range scan:
down once, then along the linked leaves** asks for the keys from 28 to 65. One walk from
the root finds the leaf where 28 would be. From there the scan never looks at an internal
node again: it reads each leaf, follows the link to the next, and stops at the first key
greater than 65. Four of the five leaves are read and marked; the result builds up in the
panel named `keys 28..65` below the tree.

## Cost

| Operation | Nodes read |
|---|---|
| Point lookup | O(log n): one on each level, always down to a leaf |
| Insert | O(log n), and at most one split on each level |
| Range scan with k results | O(log n) to find the start, then about k / (m/2) leaves |

Space is O(n). The base of the logarithm is the number of children of a node, at least
m/2, which is the point. With a few hundred separators in a node, three or four levels
address hundreds of millions of keys.

Keeping data out of the internal nodes makes them smaller, so more separators fit in a
disk page, the fan-out is higher and the tree is shallower than a B-tree over the same
records. The price is that a lookup can never stop early: it always reads a full
root-to-leaf path. Since the upper levels are few and stay in memory, that usually means
one disk read.

## Pitfalls

- **Copy or move.** Copy up from a leaf; move up from an internal node. Moving a key out
  of a leaf loses it. Copying a separator up from an internal node leaves a useless
  duplicate that breaks the count of children.
- **Which side an equal key goes.** Here a key equal to a separator is to its right. The
  search and the split must agree, or keys become unreachable.
- **Linking the new leaf.** Set the new leaf's link to the old leaf's successor first,
  then point the old leaf at the new one. In the other order the new leaf ends up linked
  to itself and the rest of the chain is lost.
- **Trusting a separator.** A separator says where to look, not that the key exists.
- **Deletion.** A leaf that falls below half full borrows from a neighbour or merges with
  it, and separators above must be updated or removed. This topic shows insertion,
  lookup and range scan only.
- **Order means different things.** Some texts define it as the maximum number of keys,
  some as the minimum. Here it is the maximum number of children.

## In practice

When a database or a file system says B-tree, it almost always means this. InnoDB stores
every MySQL table as a B+ tree on its primary key, with the rows in the leaves.
PostgreSQL's default index and SQLite's tables are B+ trees, and NTFS, XFS, Btrfs and APFS
keep their metadata in variants of one. A query such as `WHERE created BETWEEN a AND b`
is the range scan on screen: one descent, then sequential reads along the leaves, which is
the access pattern disks and caches like best.

Real implementations add to the picture here. Leaves are usually linked in both
directions, for scans in descending order. Nodes are whole disk pages, so the order is in
the hundreds and depends on key size. Separators are shortened to the shortest prefix that
still separates. And concurrent access needs care around splits, which is what B-link
trees and latch coupling are for.
