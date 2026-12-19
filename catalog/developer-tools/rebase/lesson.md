## The idea

You started a branch from the main line a while ago and made two commits. Meanwhile the
main line moved on. **Rebasing** moves your branch so that it starts from the new end of
the main line, as if you had begun the work today.

It is done in two steps. First find the **merge base**: the nearest commit that both lines
of history contain. Mark every ancestor of the new base, then walk back from the branch
through parents until a marked commit is reached. The commits passed on the way are the
ones that exist only on the branch.

Then **replay** those commits on top of the new base, oldest first. A commit is treated as
a change: the difference between its parent's file and its own. That change is applied to
the new tip by a three-way merge whose base is the commit's parent. The result is stored as
a new commit. Its content may be the same as the old one's, but its parent is different,
and a commit's id is a hash of its parent's id, its file and its message, so the id is new.

`history` shows the commits, each pointing to its parent. The line that leads to the new
base is the upper row and the branch is the lower row. The three strips are the file at the
replayed commit's `parent`, at the `commit` itself, and at the `new tip` being built. Every
letter stands for one line of a file.

The merge-base walk and the replay are the real mechanism. The history is simplified: one
file, one-letter lines, and no merge commits, so every commit has one parent and the merge
base is unique. The lining-up of versions inside each replay is computed off screen by a
longest common subsequence; [three-way merge](../three-way-merge/) shows that step by step.
The places for the new commits are drawn from the start, grey, because the player cannot
add nodes to a graph later.

## Why it works

A change that touches lines the new base left alone can be made there just as well: the
three-way merge sees that only one side differs from the base in that region and takes it.
If the new base already contains the same change, both sides agree, nothing is applied, and
the commit is dropped as empty. If the new base changed the same lines differently, there
is no mechanical answer and the replay stops.

- **clean-rebase**: `c4` and `c5` change lines that `c2` and `c3` did not touch. Both
  replay cleanly and become `c4'` and `c5'`, with new ids. The history is one line.
- **already-upstream**: `c2` on the main line made the same change as `c4`. Replaying `c4`
  changes nothing, so it is dropped, and only `c5'` is made.
- **conflict-at-second**: `c4` replays, but `c5` turns `E` into `Z` where the new base has
  `Y`. The replay stops with one new commit made and one still to do.
- **merge-instead**: the history of the first input, merged. One three-way merge of the two
  tips makes a single commit with two parents. No commit is rewritten and the history
  stops being a line.

## Cost

Finding the merge base walks each line of history once, so it takes time in proportion to
the number of commits back to the fork. Replaying k commits is k three-way merges, each
O(n·m) for files of n and m lines as written here. A merge of the same branch is one
three-way merge however many commits the branch has. The same holds for conflicts: a merge
resolves each conflicting region once, while a rebase may meet it again at every commit
that touches it.

## Pitfalls

- **The commits are new.** `c4'` is not `c4`. Anyone who already has the old commits now
  has a history that has diverged from yours. Rebase work that only you have; do not
  rebase a branch others have built on.
- **The old commits are not deleted.** They are left with no branch pointing at them, and
  can be found again until a clean-up removes them. An abandoned rebase goes back to them.
- **The replayed commits were never tested.** `c4'` is a combination of changes that did not
  exist before. The tip may work while a commit in the middle does not build, which matters
  to anyone who later searches the history with [git bisect](../git-bisect/).
- **A clean replay is textual.** No conflict means no two changes touched the same lines. It
  does not mean the program still works.
- **Real histories are not trees.** With one parent per commit the merge base is the
  [lowest common ancestor](../../trees/lowest-common-ancestor/) in a tree. Once merge
  commits exist, history is a graph, two tips can have several nearest common ancestors,
  and the tool has to choose or combine them.

## In practice

`git rebase` does this, with refinements: it recognises a change that is already upstream
by a hash of the change itself, it can reorder, combine or edit commits on the way, and it
records how a conflict was resolved so that the same one can be resolved again without
asking. `git cherry-pick` is a single replay. Many teams keep the main line linear by
rebasing each change onto it just before it lands, and merge queues do so automatically.
Coding agents meet rebasing constantly: several agents work on branches cut from the same
commit, one lands, and the others must move their work onto the new main line. An agent
has to treat a stopped replay as a real stop. It should read both sides of the conflict,
resolve it or abandon the rebase, and run the tests again afterwards, because the commits
it now has are ones nobody has run.
