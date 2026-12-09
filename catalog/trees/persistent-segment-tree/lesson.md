## The idea

An ordinary data structure forgets: after an update, the old state is gone. A persistent
structure keeps every version and lets you query any of them. The obvious way, copying the
whole structure on every update, costs `O(n)` time and memory per version. A persistent
segment tree does it in `O(log n)`.

The trick is never to change a node once it is built. A point update in a segment tree
changes the leaf and the sums of the nodes on the path above it, about `log n` nodes. Instead
of changing them, the update makes **copies** of exactly those nodes. Each copy links to one
child that is also new (the next copy on the path) and to one child that is old and is now
**shared** by both versions. The new root is the new version. Everything off the path is
reused as it is.

On screen, the nodes of version 0 are built first, as in a plain segment tree. The tags `v0`,
`v1`, `v2`… mark the root of each version; a version is nothing more than that pointer. During
an update the copies are marked *New copy* and the old subtrees they reuse are marked *Shared*.
Each copy is drawn to the right of the older nodes, so the shared links run back into the older
tree: that crossing is the sharing. The bars of `values` show version 0 throughout, with the
brackets `query` and `node` for the range asked about and the stretch of the node being visited.

In **One update, then the same range summed in the new version and the old**, version 1 sets
position 2 to 10. Four nodes are copied: the root, the node for 0 to 3, the node for 2 to 3, and
the leaf. The sum of positions 0 to 3 is then 24 starting from `v1` and 22 starting from `v0`,
because the two roots lead to different nodes for that stretch.

## Why it works

No node is ever modified after its sum is written, so every node always describes the same
values. A version's root, followed down, reaches exactly the nodes that describe that version:
the copies made by its own update, and older nodes for every stretch that update did not touch.
A query from any root is the ordinary segment-tree query, and it is correct for the same reasons.

The copy of a node starts with the old node's sum and its one untouched child; after the new
child is finished, the copy's sum is recomputed from its two children, as in an ordinary update.
The old node is still there, unchanged, for the older version.

A new version can start from **any** earlier version, not only the latest. In **Two versions
made from version 0: history branches**, versions 1 and 2 both come from version 0, and
neither contains the other's change. The sum of positions 4 to 7 in version 2 reads the node
for 4 to 7 that version 2 shares with version 0.

## Cost

| Operation | Time | New memory |
|---|---|---|
| Build version 0 | O(n) | O(n) |
| Point update (a new version) | O(log n) | O(log n) nodes |
| Range sum in any version | O(log n) | none |

After `u` updates the tree has `O(n + u log n)` nodes. **Three versions in a row: a version
reuses nodes made by any earlier one** shows that sharing is not only with version 0: version 2
links to the leaf that version 1 made for position 6, and version 3 links to the leaf that
version 2 made for position 7, as well as to the nodes of version 0.

## Pitfalls

- **Modifying a node in place.** One overwritten sum silently changes every version that shares
  the node. All changes must go to copies.
- **Using an array layout.** The usual `2i+1`, `2i+2` array has room for one version only.
  Persistent trees need nodes with explicit child links (or child indices in a pool).
- **Lazy propagation.** Pushing a tag down modifies children, so a persistent lazy tree has to
  copy those children too, or keep tags permanently on nodes and add them up on the way down.
- **Memory.** Nothing is freed while old versions can be queried. If only recent versions
  matter, old roots must be dropped so that their unshared nodes can be collected.

## In practice

The classic use is offline queries over prefixes of an array. Build version `i` by adding the
`i`-th value of the array to a tree indexed by value. Then a query about `values[l..r]`, such as
"the k-th smallest value in this range", is answered by walking versions `r` and `l - 1` side by
side and subtracting their counts. The same idea answers "how many values in `l..r` are below
x" in `O(log n)`.

More broadly, path copying is how purely functional languages make every data structure
persistent: Clojure's vectors and maps and Haskell's `Data.Map` are trees updated by copying
one path. Databases and file systems use the same copy-on-write principle to keep snapshots.
