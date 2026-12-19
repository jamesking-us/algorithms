## The idea

A hash array mapped trie (HAMT) is a map that keeps its old versions. It is a tree in which a key's
position is decided by the key's **hash**, a few bits at a time. Here the hash has eight bits and
each level of the tree uses two of them, lowest pair first, to choose one of four **slots**. The
caption of every insert lists the four slots the key's hash chooses, one per level.

A node with four slots would mostly hold empty ones. So a node stores only the children it has,
packed in slot order, and a four-digit **bitmap** that says which slots those are. The bitmap is the
node's label in the `trie` picture, slot 0 on the left: `0110` means slots 1 and 2 are filled, and
the node has exactly two children. To find the child for a slot, count the 1s before it in the
bitmap: that count is the child's index. A leaf shows its key, with the value beside it.

Nodes are never changed after they are made. An insert builds a **new** root: it copies the nodes on
the one path its hash follows, puts the new leaf in the copy, and points every other child at the
old, untouched subtrees. Nodes made by the current insert are marked **New node**. The `root`
pointer then moves to the new root. If nothing else refers to the old root, the nodes that only it
could reach are freed (in a real program the garbage collector or a reference count does this).

## Why it works

The hash alone decides the path, so a lookup never compares keys until it reaches a leaf, and two
keys only share a path for as long as their hashes share leading pairs of bits.

- **split**: six inserts. `ant` (slots 2-1-1-3) is alone in slot 2 of the root, so it sits right
  under it. `emu` (2-1-2-2) agrees with `ant` on the first two levels, so the leaf is replaced by a
  chain of nodes that goes down until the hashes part at the third level. Each insert copies only
  the path it touches; the other subtrees stay where they were.
- **versions**: after four inserts the root is kept as `v1`. Setting `emu` to 9 then makes three new
  nodes along the path and a new leaf. The subtrees the old root also has are marked **Shared with
  the saved version**, and nothing is freed, because `v1` still reaches every old node. The two
  lookups at the end read `emu` in both versions: 9 in the current one, 4 in `v1`.
- **miss**: lookups follow the `cur` pointer down, and each caption does the bitmap arithmetic.
  `pig` wants slot 3 of the root, whose bitmap `1110` has a 0 there, so the miss is decided at the
  root without touching a key. `koi` gets one level further before meeting a 0. `owl` is led to a
  leaf that holds `cod`: only here are two keys compared. The node that decides is marked **Miss
  decided here**.
- **collision**: `emu` and `wasp` have the same eight-bit hash, so no number of levels separates
  them. When the bits run out, both go into one node labelled `same`, a plain list that a lookup
  searches key by key.

Because nodes are immutable, sharing them is safe: nobody holding `v1` can observe the later insert.

## Cost

A lookup or an insert visits one node per level. With a hash of h bits and b bits per level the
depth is at most h / b, and for n keys spread evenly it is about log n to the base 2^b: O(log n),
with a base large enough that it is often described as "effectively constant". An insert makes at
most one new node per level plus the leaf, so a new version costs O(log n) memory, not a copy of
the map. The bitmap makes a node as small as its number of children; counting the 1s below a bit is
a single machine instruction (population count) on current processors.

Keys whose whole hashes are equal cost a linear search of their collision node. With a real
32-bit or 64-bit hash that is rare; with the eight bits used here it is easy to arrange.

## Pitfalls

- **The child's index is not the slot number.** It is the number of filled slots before it. Using
  the slot as an index reads past the end of a packed node.
- **Changing a node in place** is faster and wrong as soon as any other version shares it.
  Implementations that allow it do so only for nodes they can prove are not yet shared.
- **Running out of hash bits.** A trie that keeps branching on a hash that has been used up loops
  for ever on two colliding keys. Either store colliding keys in a list, as here, or rehash.
- **Counting the wrong bits.** The mask must cover the slots strictly before the one wanted.
- **Order.** The tree is ordered by hash, so it cannot answer range queries or list keys in order.

## In practice

The sizes here are scaled down to fit a screen. Real implementations use five bits per level, 32
slots per node and a 32-bit bitmap; the eight-bit hash is the low byte of 32-bit FNV-1a, and a real
map would use all of its hash. The structure was described by Phil Bagwell in 2001, and it is the
standard map and set of languages built around immutable data, among them Clojure, Scala and
Haskell's unordered containers, and of persistent-collection libraries elsewhere. Version control
of in-memory state, undo histories and lock-free readers all lean on the same property: an old root
is a complete, unchanging snapshot.

The mutable ancestor is the ordinary [hash map](../hash-map/), which is faster when no old version
is needed. The copying of one path and sharing of the rest is the idea of the
[persistent list](../../linear/persistent-list/) carried from a list to a tree.
