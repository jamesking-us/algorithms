## The idea

A version-control system has to keep every version of every file, and most versions of most
files are the same as the one before. Git's answer is a store with one rule: **an object is
kept under the hash of its own content**. To write something, hash it; if an object with
that hash is already there, the write is finished and nothing was stored.

Three kinds of object are enough to hold a history.

- A **blob** is the content of one file, and nothing else: no name, no date.
- A **tree** is a directory listing: each file name with the hash of its blob.
- A **commit** names one tree (the whole snapshot), the commits it follows (its
  **parents**) and a message.

On screen, `objects` shows the store. Commits are in the top row, trees in the middle and
blobs along the bottom, and each node shows its hash. An edge from a tree to a blob carries
the file name; an edge from a commit is labelled `tree` or `parent`. `content` is the text
being hashed and `hash` is the result. A node is marked in one way when the commit being
made writes it, and in another when the write found it already stored.

The store, the three kinds of object and the sharing are the real mechanism. The rest is
scaled down. A file is a few letters. The hash is 32-bit FNV-1a folded to 16 bits so that
four hex digits fit in a node, where Git uses 160 or 256 bits. There is one flat directory,
where Git nests a tree inside a tree for each subdirectory. And the picture has a grey place
for every object from the first step, because the player cannot add nodes to a graph later:
a first run that is not shown finds out which objects there will be.

## Why it works

The hash of a blob depends only on its bytes, so the same file in two commits, or under two
names, is the same object. The hash of a tree depends on its names and blob hashes, so two
commits with an identical directory share the tree as well. The hash of a commit covers its
tree and its parents, and so, through them, every file and all of the history behind it.
Nothing can be changed without changing the hash it is stored under, which is why a commit
id names a whole history exactly. This is a [Merkle tree](../../trees/merkle-tree/) in
which nodes may be shared, and it is what lets
[Merkle tree sync](../merkle-tree-sync/) skip everything under two equal hashes.

- **one-file-changed**: `c1` writes five objects. `c2` changes `main` only, and writes one
  blob, one tree and one commit; the blobs of `notes` and `util` are found, not written.
  Two snapshots take eight objects where storing them whole would take ten.
- **first-commit**: three files give three blobs, a tree and a commit. Nothing is shared
  yet, because nothing is stored yet.
- **identical-files**: `copy` and `notice` hold the same text. The second write finds the
  blob of the first, and the tree lists one hash under two names.
- **branch-and-merge**: `c2` and `c3` both follow `c1`, and each changes a different file.
  The merge commit `c4` has both as parents. Its two blobs already exist, one from each
  branch, so it writes only a tree and a commit.

## Cost

Writing an object hashes its content once and looks the hash up. The lookup here walks a
short list; Git turns the hash into a file path or an index entry and finds it in near
constant time. A commit that changes k of n files in one directory writes k blobs, one tree
and one commit. With nested directories it writes one tree for each directory on the path
to a changed file, and every other subtree is shared by hash. The store grows with the
number of distinct contents, not with the number of commits times the number of files.

## Pitfalls

- **Sharing is all or nothing.** Change one byte of a large file and the new blob is a full
  copy; the two versions share nothing. Git recovers that space later, when it packs
  objects and stores similar ones as differences. The
  [content-defined chunking](../content-defined-chunking/) topic shows another way to share
  parts of a file.
- **A commit is a snapshot, not a change.** No object here says "line 3 was edited". The
  change is worked out when asked for, by comparing two trees.
- **A branch is not an object.** It is a name outside the store that holds one commit hash.
  Objects that no name leads to stay in the store until a clean-up removes them.
- **Short hashes collide.** With 16 bits, two different contents can share a hash, and this
  store would then return the old object for the new content. That is a property of the
  display size. A real store depends on collisions being out of reach.
- **The listing must be canonical.** The tree sorts its entries by name. If it did not, the
  same directory could hash two ways and identical trees would not be recognised.

## In practice

Git writes each object as a header and the content, compressed, in a file named by its
hash, and later gathers objects into pack files. A tree entry also holds a file mode, and a
commit an author and a date. Mercurial, container image layers, build caches and package
stores are content-addressed in the same way. For a coding agent the model matters more
than the format. Creating a branch or a second working tree costs almost nothing, since
only new content is written, so parallel agents can each have their own. A commit id
pins the exact state of a repository, which makes a run reproducible and a cache key
trustworthy. And an agent that needs to know whether a directory changed can compare two
tree hashes without reading a single file.
