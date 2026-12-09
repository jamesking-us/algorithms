## The idea

A 2-3 tree is a search tree with two kinds of node:

- a **2-node** holds one key and, unless it is a leaf, two children: the keys smaller than
  its key on the left, the larger ones on the right;
- a **3-node** holds two keys and, unless it is a leaf, three children: the keys below
  the first key, the keys between the two, and the keys above the second.

And one rule: **every leaf is at the same depth.** It is the B-tree of order 3, and it is
drawn the same way: a box with a cell per key, and a link from each gap between keys.

To **search**, start at the root, compare the key with the one or two keys of the node,
and either stop or follow the link from the gap where the key would be. The pointer `cur`
marks the node being read.

To **insert**, search for the key. A new key always goes into the **leaf** where the
search ends. A 2-node leaf becomes a 3-node and that is all. A 3-node leaf becomes a
*4-node*, three keys `[s, m, l]`, which is not allowed, so it **splits**: `s` and `l`
become two 2-nodes and `m` moves up into the parent, between them. The parent has gained
a key and a child, so it may become a 4-node and split in turn. When the root splits, the
middle key becomes a new root, and the variable `height` goes up by one.

## Why it works

A split keeps the search order: `s` and its children are below `m`, `l` and its children
above it, and `m` lands in the parent exactly in the gap where the old node hung.

A split also keeps every leaf at the same depth, because it does not move any node up or
down: it turns one node into two nodes on the same level and hands one key to the level
above. The only way the tree gets taller is a new root, which puts *every* leaf one level
deeper at once. The tree grows at the top, not at a leaf, and that is why it cannot lose
its balance.

## Cost

With every leaf at depth `h − 1`, a tree of height `h` has between `2^h − 1` keys (all
2-nodes) and `3^h − 1` keys (all 3-nodes). So the height is between `log₃(n + 1)` and
`log₂(n + 1)`, and search, insert and the splits on the way back up all take `O(log n)`.
Most inserts split little: over a sequence of inserts the number of splits is `O(1)` per
insert on average.

- **Ten keys in rising order, then a search that hits and one that misses.** Rising keys
  turn an ordinary search tree into a list. Here, from the third key on, every second
  key overfills the rightmost leaf and splits it, and the seventh key causes a split and
  then a root split. Ten keys end in a
  tree of height 3, and searching for 70 and for 75 reads at most three nodes each.
- **Eleven keys in mixed order, a repeated key, and two searches.** The seventh key, 90,
  splits its leaf `[70, 80, 90]` and then the root `[20, 50, 80]`. The repeated 30 is found
  on the way down and changes nothing. 35 is found in a leaf; 65 is missing, and the
  search ends in the leaf where it would go.
- **Fifteen keys; the last one splits a leaf, its parent and the root.** Before the last
  insert, the path to the leaf `[17, 32]` is all 3-nodes. Adding 20 splits the leaf
  `[17, 20, 32]`, which sends 20 to the parent and makes it `[4, 20, 37]`, which sends 20
  to the root and makes it `[20, 46, 67]`, which splits into a new root `[46]`: the height
  goes from 3 to 4.

## Pitfalls

- **Inserting into an inner node.** New keys go into leaves only; a key enters an inner
  node only by moving up from a split.
- **Splitting off by one.** The 4-node has four children; the first two go with `s` and
  the last two with `l`, and the new node must be placed right after the old one in the
  parent's children.
- **Forgetting the root.** A split of the root needs a new root, and the tree's root
  reference must change.
- **Deletion is harder.** Removing a key from a leaf can leave it empty; it must borrow a
  key from a sibling or merge with it, and merges can cascade to the root. This topic
  shows insertion only.

## In practice

2-3 trees (Hopcroft, 1970) are rarely implemented as such, because nodes of two sizes are
awkward to manage. Their value is as a model: a B-tree is the same idea with wider nodes,
and red-black and AA trees are binary trees that encode 2-3 or 2-3-4 trees, a 3-node
being two binary nodes joined by a red link. Learning the splits here makes the
rotations and recolourings of those trees easier to follow.
