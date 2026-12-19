## The idea

A line diff compares two versions of a program as lists of lines. Rename one variable and
it reports a whole line removed and another added. Move a function and it reports the
function deleted in one place and written again in another. Neither report says what
happened. A **syntax-tree diff** compares the two versions as the trees a parser makes of
them, and describes the change in the program's own terms.

It works in two phases, then reads off the answer.

1. **Top-down.** Give every node a hash that covers its whole subtree. Going down from the
   root of the old tree, if the new tree contains a subtree with the same hash, the two are
   identical: match them node for node and do not look inside. Otherwise try the children.
2. **Bottom-up.** Go through the old nodes that are left, children before parents. Match a
   node with the unmatched new node of the same kind that shares the largest part of its
   children, provided that is at least half. Then pair off their remaining children that
   have the same kind.
3. **Edit script.** A new node with no partner is an **insert**; an old one, a **delete**.
   A matched pair with different names is an **update**. A matched node whose parent
   changed, or that is out of order among its siblings, is a **move**.

`old tree` and `new tree` are drawn side by side and nodes are marked as they are matched.
`edit script` lists the edits in order. The last three values compare its length with what
a line diff of the same two versions removes and adds.

The matching and the script are the real algorithm, the one published as GumTree, in a
reduced form. The trees are given in the input, already built: there is no parser here, and
a node is just a kind such as `call` or `=`, and a name. The line diff is computed off
screen by a longest common subsequence, as in [Myers diff](../../strings/myers-diff/), and
only its totals are shown.

## Why it works

Most of a program is untouched by any one change. Hashing finds those parts at once,
whatever their position, which is why a moved function costs one edit: its subtree is
matched whole and only its place differs. Around the unchanged parts sit the nodes that
contain a change. Such a node still has mostly the same children as before, so "same kind,
at least half the children in common" picks out its counterpart, and what is left
unmatched below it is the change itself.

- **renamed-variable**: `rate` becomes `tax`. The `print` call is matched whole. The
  multiplication is matched bottom-up because `price` is under both, and its other
  operands are paired: one update. A line diff replaces the line.
- **moved-function**: `area` goes from first to last. All three functions are matched by
  hash. Under the root, `peri` and `main` are still in order and stay; `area` is the one
  move. A line diff removes two lines and adds two.
- **added-argument**: `send(msg)` gains `key`. Everything else pairs up, and one insert is
  left.
- **rewritten**: the new program shares no subtree with the old, and no pair of nodes has
  half its children in common, the two roots included. The script deletes all six old
  nodes and inserts all four new ones. A tree diff has nothing to add when nothing is
  kept.

## Cost

Hashing is one pass over each tree. As written, the top-down phase compares an old node
with every new node, and the bottom-up phase tries every unmatched new node as a partner,
so both are O(n·m) for trees of n and m nodes; an index from hash to nodes makes the first
phase nearly linear. Choosing which siblings stay is a longest increasing subsequence
among the children of one node. All of this is a heuristic. An edit script that is
provably shortest costs far more: about cubic time without moves, and the problem is
NP-hard once moves are allowed.

## Pitfalls

- **The script is not guaranteed to be shortest.** A subtree that occurs twice is matched
  with the first copy found, and the wrong pairing shows up as moves that did not happen.
- **Half is a cut-off, not a truth.** A function rewritten a little past the threshold is
  reported as deleted and inserted, as in **rewritten**, although a person would call it
  edited.
- **A lone leaf is not evidence.** The name `x` occurs all over a program. Leaves are
  matched only through their parents, never by hash alone.
- **An update is not a rename.** Renaming a variable used in ten places gives ten updates.
  Knowing that they are one rename needs the scopes, which a syntax tree does not have.
- **Only what the parser keeps can differ.** Layout is invisible, which is usually wanted.
  If comments are not in the tree, a changed comment is no change at all.
- **The file has to parse.** A half-edited file with a syntax error has no tree to diff,
  and every language needs its own parser.

## In practice

GumTree, by Falleri, Morandat, Blanc, Martinez and Monperrus, is the reference for this
two-phase matching; it adds an exact tree comparison for small subtrees that the bottom-up
phase could not settle. The edit-script step goes back to Chawathe and colleagues' work on
change detection in structured documents. Structural diff tools for reviewing code,
refactoring detectors and studies of how programs are repaired all build on this. For
coding agents it is useful in both directions. A change described as "move this function,
rename that argument" is a better summary for a reviewer than forty changed lines. And an
agent that compares its patch with a reference at the level of trees is not misled by
formatting, where a line diff would report differences everywhere.
