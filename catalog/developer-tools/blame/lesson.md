## The idea

You are reading a line of code and want to know why it is there. **Blame** answers the first
half of that question: for every line of the file as it is now, it names the commit that
last changed it. The commit's message, and the change it was part of, are where the reason
is usually written down.

The search runs backwards through history. Start with all the lines of the newest version.
Compare that version with its parent's. A line the parent already has was not introduced
here, so the question passes to the parent, at whatever line number it has there. A line
with no partner in the parent was introduced by this commit, and is settled. Then do the
same one commit further back with the lines that are left, until none is.

`history of each line` has one row for each line of the newest file and one column for each
commit. A cell holds the line number that line has in that commit's version, so reading a
row from right to left follows one line back through time, and the numbers shift as lines
above it come and go. The row ends at the commit that is blamed. `lines not settled` counts
what is still being traced.

The backward walk and the passing of lines to the parent are the real algorithm. The
comparison of two versions is computed off screen, as a longest common subsequence, and
only summarised in a caption; [Myers diff](../../strings/myers-diff/) shows how a diff is
found. The history here is a straight line of at most four commits with one file.

## Why it works

A diff between a commit and its parent splits the lines of the commit into two kinds: kept
from the parent, or new. A kept line is the same line in both versions, so whoever
introduced it in the parent's history introduced it here. A new line has no earlier
history to look into. Every line is therefore passed back until it reaches the commit in
which it is new, and that happens exactly once.

- **three-commits**: seven lines. `c3` added two lines and changed the `print` line, `c2`
  added the `if`, and three lines go all the way back to `c1`. Their line numbers change
  from column to column as lines are inserted above them.
- **inserted-above**: two commits insert lines at the top. `def run():` is line 3, then 2,
  then 1, and is still blamed on `c1`. Blame follows content, not position.
- **reformatted**: `c3` only adds spaces. Every line it touched is new as far as a diff can
  tell, so `c3` takes the blame for three of the four lines, and the commits that wrote
  them are hidden.
- **reformat-ignored**: the same history with `c3` on an ignore list. Where an ignored
  commit replaced a run of lines by a run of the same length, the lines are paired off in
  order and passed on. The blame falls on `c1` and `c2` again.
- **deleted-and-re-added**: `check` was written in `c1`, deleted in `c2` and put back in
  `c3`. It is blamed on `c3`. The line in `c1` is a different line that happens to read the
  same.

## Cost

Each step back is one diff, O(n·m) for versions of n and m lines as written here, and the
walk stops as soon as every line is settled. Over h commits that is O(h·n·m) at worst. Real
tools skip commits that did not touch the file, which most do not, and use a diff that is
fast when little changed. Even so, blame on a large old file is one of the slower things a
version-control system is asked to do.

## Pitfalls

- **Blame names the last change, not the author of the idea.** A reformat, a rename or a
  moved block makes the newest commit responsible for lines it did not think of.
- **The answer depends on the diff.** Where the same line occurs several times, such as a
  blank line or a closing bracket, more than one alignment is longest, and a different
  choice blames a different commit.
- **Ignoring by position is a guess.** It works when a line was changed in place. If the
  ignored commit turned one line into two, there is no pairing, and here those lines stay
  blamed on the ignored commit.
- **A moved line looks deleted and added.** A line diff cannot tell. Real tools can search
  for the removed text elsewhere in the same commit, at extra cost.
- **Deleted lines are not in the table.** Blame starts from what the file contains now. To
  find who removed something, search the history forwards or use
  [git bisect](../git-bisect/), which finds the commit that changed a behaviour, not a
  line.

## In practice

`git blame` implements this walk over a history with merges: at a merge commit a line is
passed to whichever parent has it. It can ignore changes in spacing, detect lines moved or
copied from elsewhere, and skip commits listed in an ignore file, which projects use for
bulk reformatting. Editors show the result beside each line, and review tools link it to
the discussion of the change. For a coding agent blame is a cheap way to recover intent
before editing: the blamed commit's message and the other lines it changed often explain a
check that looks unnecessary. It also tells an agent which change to look at when a line is
implicated in a failure. The reverse lesson matters too: an agent that reformats a file
while fixing a bug takes the blame for every line, so formatting belongs in a commit of its
own that can be ignored.
