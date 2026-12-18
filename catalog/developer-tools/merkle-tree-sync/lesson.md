## The idea

Two machines each hold a copy of the same sixteen files, and some files may have changed on
one side. They want to find which, without sending the files, and without even sending one
hash per file if they can avoid it.

Each side summarises its copy as a **hash tree**. A leaf holds the hash of one file. Every
node above holds the hash of its two children's hashes. The root therefore depends on every
file: change one byte anywhere and the root changes, along with every node on the path
from that file up to it, and nothing else.

To synchronise, compare from the top. If the two roots are equal, the copies are identical
and the work is done. If they differ, compare the two children. A child whose hashes match
covers files that are all the same, so everything below it is skipped. A child whose hashes
differ is followed down. The descent ends at the leaves that differ, which are the files to
transfer.

`our tree` is drawn in full, with the hash in each node and the file name under each leaf.
`their hash` shows the hash the other side holds for the node being compared, and `hashes
compared` counts the comparisons. Nodes are coloured as equal, as differing, or, for a
leaf, as a file that differs.

The tree and the descent are the real mechanism. The second machine is a stand-in: its tree
is built in the same program and read directly, where a real sync asks for each hash over a
network. The hashes are 16 bits so that four hex digits fit in a node; real systems use 160
bits or more. Both sides also agree in advance on the list of file names, so the trees have
the same shape.

## Why it works

Equal hashes mean equal contents, as far as the hash can be trusted, and a node's hash
covers everything beneath it. One comparison can therefore clear a whole subtree. A
differing file makes every node above it differ, so following the differing nodes cannot
miss it.

- **nothing-changed**: the roots match. One comparison settles sixteen files.
- **one-changed-file**: file `k` differs. The root differs, and at each of the four levels
  below, two children are compared and one is followed: nine comparisons.
- **one-file-added**: we have no file `f`. A missing file hashes as empty content, so its
  leaf differs like any other, and the same nine comparisons find it.
- **changes-everywhere**: four files differ, spread across the tree. Their paths share few
  nodes, and 23 hashes are compared, more than the 16 a flat list of file hashes would
  need.

## Cost

Building the tree hashes every file once and adds n − 1 inner nodes. With d differing files
out of n, the descent compares at most about 2·d·log₂ n hashes, since each differing file
has a path of log₂ n nodes and two children are compared at each step. When d is small
that is far below n. When changes are everywhere it approaches 2n − 1, every node in the
tree. After an edit only the path above the edited file is rehashed, log₂ n nodes.

## Pitfalls

- **A tree is not always the cheaper choice.** **changes-everywhere** loses to a flat
  comparison. The tree pays off when most of the data is unchanged, which is the usual
  case for a sync.
- **Round trips, not hashes, may be the real cost.** Descending one level per request takes
  log₂ n exchanges. Protocols send a whole level, or several, at a time.
- **Both trees must have the same shape.** Here the list of names is agreed beforehand. If
  each side built its tree over its own files in order, one added file would shift every
  later leaf and nothing would match. Real designs fix the shape some other way: by
  splitting the range of key hashes, or by using the directory structure itself.
- **Short hashes collide.** With 16 bits, two different files share a hash once in 65,536
  pairs, and such a difference would be skipped silently. This is display size only.
- **This is not the membership proof.** The Merkle tree topic in the trees module builds the
  same structure to prove that one item belongs to a set, using one path. Here two whole
  trees are compared to find every difference.

## In practice

`git` stores every directory as an object whose hash covers the hashes of its entries, so
two commits with the same directory hash share that whole subtree, and a comparison of two
versions never descends into it. Replicated databases compare hash trees between replicas to
find and repair the ranges that have drifted apart. Content-addressed build caches and file
synchronisers use the same structure. Coding agents rely on it whenever a workspace is
copied between machines: a sandbox that receives a repository, or a remote build that
receives the agent's edits, transfers only the files under the differing nodes. The root
hash is also a cheap answer to a question agents ask often, namely whether anything in the
workspace has changed since it was last examined.
