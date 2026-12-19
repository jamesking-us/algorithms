## The idea

An agent that edits files will sometimes make things worse. The cheapest repair is to go
back: restore the workspace as it was before the bad step and try something else. That
needs a copy of the workspace from before every step, and copying every file before every
step is too slow and too large to do by default.

A **copy-on-write tree** makes the copy almost free. Keep the workspace as a tree of
entries, directories above and files at the leaves, and never change an entry once it
exists. To write a file, make a new leaf, then a new copy of its directory that points to
the new leaf and to all the old siblings, and so on up to a new root. Everything off that
one path is shared between the old tree and the new one. A **snapshot** is then a pointer
to a root. Taking one copies nothing. A **rewind** moves the current pointer back to a
snapshot. Two attempts that start from the same snapshot are two roots that share
everything neither of them changed.

The picture `workspace` draws every entry that exists. The pointer `head` is the current
root. A snapshot is taken before each step, and the root it holds is labelled `s0`, `s1`
and so on. Entries a step has just made are coloured as new, and a new file carries its
version, such as `v2`. The table `cost` has one row per step: the files written, the
entries copied, and the entries a full copy of the tree would have made. When a step sends
something, the table `sent messages` records it.

The tree, the path copying, the snapshots and the release of unreachable entries are the
real mechanism. The agent is a stand-in: the steps are a script in the input, the files
have a name and a version number and no content, and no message is sent anywhere.

## Why it works

An entry is never changed, so a pointer to a root keeps meaning the same tree for as long
as it is held. Nothing later can disturb it, which is why a snapshot needs no copy. A write
has to make a new version of the file and of every directory above it, because each of
those now has a different child. It has to make nothing else.

- **three-steps-then-rewind**: the workspace has 11 entries. Fixing `src/core/db` copies 4
  of them: the file, `core`, `src` and the root. Adding to `tests/t_db` copies 3. The third
  step rewrites `src/app` and `src/util`; both lie under `src`, so the two writes share
  one new `src` and one new root, 4 entries in all. The rewind to `s2` moves `head` back
  and releases those 4, since nothing points to them any more. A smaller change to
  `src/app` then copies 3. In all 14 entries were copied where full copies would have made 44, and
  the four versions still kept are held in 21 entries.
- **touch-every-file**: a step that reformats all 7 files makes a new copy of every
  directory as well: 11 new entries, the same as a full copy. Sharing saves nothing when
  nothing is left unchanged. The method costs no more than a full copy here, and no less.
- **two-branches**: after a first step, attempt A patches `db`. It is kept as `s2`, the
  workspace goes back to `s1`, and attempt B patches `api` and `app`. Both attempts now
  exist side by side. Each has its own root, `src` and `core`; the `tests` directory from
  step 1 and `notes` are drawn once and belong to both. Four versions are held in 23
  entries, not 44.
- **message-outside**: between two file steps the script sends a message saying the fix
  is deployed. The rewind to `s0` restores every file to its first version. The message
  is marked in its table and stays there: it was never in the tree, so moving a pointer
  cannot take it back. The workspace now says the fix was never made and the team has been
  told that it was.

## Cost

A write copies one entry per level: O(depth) for a balanced tree, and O(n) if the tree is
a single chain. Copying a directory also copies its list of children, so a directory with
thousands of files makes each write below it expensive; real systems keep such lists in a
tree of their own. Several writes in one step share the copies of the directories they
have in common. A snapshot and a rewind are O(1). Space is the first tree plus what each
step copied. Finding which entries can be released means walking from every root still
kept, which is O(entries) as done here; reference counts on entries make it proportional
to what is released.

## Pitfalls

- **The steps are scripted.** No agent chooses them and no step is judged good or bad by
  the program; the input says when to rewind. Deciding that a step went wrong is the hard
  part, and it is not shown here.
- **A rewind covers only what is in the tree.** A sent message, a payment, a row written
  to a database elsewhere, a deployed build: none of these come back. Either hold such
  actions until the work is accepted, or pair each with an action that undoes it; the
  **Saga with compensation** topic shows that pattern.
- **The agent's own memory is outside the tree too.** After a rewind the files are old and
  the conversation still describes the abandoned step as done. Rewind the two together, or
  tell the agent what was undone.
- **Never change an entry in place.** One write through an old pointer silently changes
  every snapshot that shares the entry. The code here lets a step change only the entries
  it made itself in that same step, which no snapshot can reach yet.
- **Snapshots keep things alive.** Every snapshot holds on to all it can reach. A long run
  with a snapshot per step grows until old snapshots are dropped, so decide how many to
  keep.
- **Depth and width decide the saving.** A flat workspace with everything in one directory
  copies that whole directory list on every write. The figures here come from one small
  tree and say nothing about any real repository.

## In practice

Version-control systems store a project this way: Git names each file and each directory
listing by a hash of its content, so a commit that changes one file adds one new file
object and one new listing per directory above it, and a branch is a pointer to a commit.
File systems such as ZFS and Btrfs take snapshots by copy-on-write of blocks, and
container images stack read-only layers under one writable layer. The general technique
is path copying, described by Driscoll, Sarnak, Sleator and Tarjan in "Making Data
Structures Persistent" (1989); the **Persistent list (path copying)** and **Persistent
segment tree** topics show it on a list and on a tree of sums. Coding agents commonly take
a checkpoint of the files before each edit so that a person can return to any earlier
point, and they say plainly that commands with effects elsewhere are not covered.
