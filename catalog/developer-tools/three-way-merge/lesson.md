## The idea

Two people start from the same version of a file and each changes their own copy. A merge
has to produce one file with both sets of changes. Comparing the two copies with each other
is not enough: where they differ, you cannot tell which side changed and which side kept the
original. The version both started from, the **base**, settles it. Whatever differs from
the base is a change, and whatever equals it is not.

On screen every letter stands for one line of a file. Three strips show `ours`, `base` and
`theirs`, and a fourth, `merged`, is built from left to right. The merge first lines each
copy up with the base, then walks all three together. A line that both copies still have
is **stable** and is copied across. The lines between two stable lines form a region that
somebody changed, and there are three cases:

- only one side differs from the base there: take that side;
- both sides differ, in the same way: take the change once;
- both sides differ, in different ways: a **conflict**. The merge writes both versions
  between markers, shown here as `<ours|theirs>`, and leaves the choice to someone else.

This is the real algorithm of the classic `diff3` tool. Two things are simplified. A line is
a single letter, so there is nothing inside a line to look at. And the lining-up of each
copy with the base is computed off screen, by a longest common subsequence; the Myers diff
topic shows how that is found efficiently.

## Why it works

The rule encodes one assumption: a change made by one side, in a place the other side left
alone, is wanted. A region where one copy equals the base carries no intent from that side,
so the other side's version can replace it without losing anything. Only when both sides
express a different intent for the same region is there nothing mechanical to do.

- **disjoint-edits**: ours rewrites line C as X. Theirs deletes F and adds Y after G. The
  three changes are separated by stable lines, each is taken, and `merged` reads ABXDEGYH.
- **same-edit-twice**: both sides turn B into X. That is taken once, not reported as a
  conflict. Ours also adds N and theirs deletes G, and both go through.
- **real-conflict**: the base has CD. Ours makes it XY and theirs makes it CZ. Both changed
  the region and they disagree, so it is a conflict. The later deletion of G by theirs is
  still merged cleanly: a conflict stops nothing but its own region.
- **edit-beside-deletion**: ours changes C and theirs deletes D. They touch different
  lines, but the lines are neighbours, with no stable line between them, so they fall into
  one region and conflict. A person would probably accept both. The algorithm cannot know
  that.

## Cost

Lining a copy of m lines up with a base of n lines by the textbook table takes O(n·m) time
and space, once per side. That is what the header counts. Real tools use the Myers algorithm,
which is much faster when the copies are close to the base. The walk that follows is a single
pass over the three files.

## Pitfalls

- **A clean merge is not a correct program.** One side renames a function and the other adds
  a call to its old name, in another part of the file. No region is changed by both, the
  merge is clean, and the result does not compile. Merging is about text. The merged code
  still has to be built and tested, which is what the merge queue topic is about.
- **Conflicts depend on the alignment.** A longest common subsequence is often not unique,
  and files full of repeated lines (blank lines, closing braces) can be lined up in ways no
  person would choose, giving odd conflicts or odd clean merges.
- **Adjacent is treated as overlapping.** As in **edit-beside-deletion**, changes with no
  untouched line between them conflict even when they are independent.
- **The base must be the right one.** With a base that is not the true common ancestor,
  changes are attributed to the wrong side: something one side deliberately removed comes
  back, or the reverse.
- **Showing only two sides hides the intent.** A conflict is far easier to resolve when the
  base is shown as well, because then each side's change can be read off.

## In practice

`diff3` has done this since the 1970s, and every version control system merges this way.
`git` finds the base as the common ancestor of the two commits and, when there are several,
merges them first to make one. Coding agents meet three-way merges constantly: several agents
working in parallel, each on its own branch or working copy, are combined exactly like
this, and an agent whose branch has fallen behind must merge or rebase before its change can
land. When a conflict comes back, a capable agent can often resolve it, but it needs all
three versions to see what each side meant, and it must run the tests afterwards for the
reason given above.
