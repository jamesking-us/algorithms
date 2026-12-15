## The idea

A diff lists what to delete from one sequence and what to insert to get another. Many lists
do the job, and the useful one is the shortest, because it keeps as much as possible
unchanged. Myers' algorithm finds a shortest **edit script** and does it in time that depends
on how different the sequences are, not only on how long they are. It is the algorithm behind
most diff tools.

Picture a grid with sequence a along the top and b down the side. The `edit graph` table is
that grid. Start at the top left corner. A step right deletes the next character of a, a
step down inserts the next character of b, and where the two characters agree a diagonal
step keeps the character and costs nothing. A run of diagonal steps is called a **snake**.
The shortest edit script is the path to the bottom right corner with the fewest right and
down steps.

Number the diagonals by k = x - y, where x counts characters of a used and y characters of
b. The algorithm works in rounds D = 0, 1, 2, ... (the variable `edits`). In round D it
finds, for every diagonal that D edits can reach, the furthest point on it, and stores its x
in the `furthest x` row. Each cell of the edit graph that is reached shows the round that
reached it, and cells entered along a snake are blue. When a furthest point is the corner,
the search stops. The path is then traced back through the saved rounds in orange, and the
`diff` row spells the script: a space before a kept character, `-` (grey) for a deletion and
`+` (green) for an insertion.

## Why it works

After D edits a path is on a diagonal between -D and D, and one edit moves it to a
neighbouring diagonal. So the furthest point on diagonal k with D edits comes from the
furthest point with D - 1 edits on diagonal k + 1 (one step down) or on k - 1 (one step
right), whichever gets further, followed by its snake. Going as far as possible is always
safe: a path that is further along a diagonal can do everything a path behind it can. Only
one number per diagonal has to be kept, and the first round that reaches the corner gives
the smallest D. That D equals N + M - 2 · LCS, since every character outside a longest common
subsequence is deleted or inserted.

- **classic**: `ABCABBA` to `CBABAC`, the example from Myers' paper. Five rounds reach the
  corner: delete A and B, keep C, insert B, keep A and B, delete B, keep A, insert C. Only
  27 of the 56 points are ever touched.
- **one-change**: `MISSISSIPPI` loses one S. Round 0 runs a snake of six characters down the
  main diagonal, and round 1 finishes with a snake of four. A full table would have 132
  cells. This is the case the algorithm is built for.
- **insertions-only**: `ACEG` to `ABCDEFG`. The path steps down three times with single
  matches between, D = 3.
- **nothing-in-common**: `ABCD` to `XYZ` share no character, so there are no snakes and D is
  N + M = 7. Every round widens the band by a diagonal on each side, which is the worst
  case.

## Cost

Round D handles D + 1 diagonals, so reaching the answer takes O(D²) diagonal steps plus the
snakes, and at most O((N + M) · D) in total. For similar sequences that is close to linear,
and on random sequences the expected time is O(N + M + D²). The dynamic-programming table
for edit distance always costs O(N · M). The `furthest x` array needs one entry per diagonal.
Walking back needs the array as it was after every round. This implementation saves whole
copies, O((N + M) · D) space; saving only the 2D + 1 entries round D can use brings that to
O(D²). Myers' linear-space refinement finds the middle snake by searching from both ends at
once and recurses on the two halves, as in Hirschberg's algorithm.

## Pitfalls

- **The diagonal index is negative half the time.** The array is indexed by k plus an
  offset. Forgetting the offset is the classic bug.
- **The two edge diagonals have only one neighbour.** At k = -D the path must come from
  above, and at k = D from the left. The condition in the code handles both before comparing
  neighbours.
- **The loop visits points outside the grid.** On a diagonal that leaves the grid the
  furthest x can pass the right or bottom edge. Those points are harmless, never extend, and
  are not drawn here. `furthest x` shows only the diagonals -M to N that cross the grid.
- **Ties decide the look of the diff.** When both neighbours reach equally far the code
  steps right, so deletions come before insertions. Another choice gives another script of
  the same length.
- **Shortest is not always clearest.** A minimal script can pair up unrelated braces or blank
  lines. Diff tools shift and merge hunks afterwards, or use variants such as patience and
  histogram diff that anchor on rare lines first.
- **There is no "replace" step.** A changed character is one deletion and one insertion,
  D = 2, where Levenshtein distance counts 1.

## In practice

GNU diff and the default diff of Git are implementations of this algorithm with the
linear-space refinement and with cut-offs that give up on optimality when D grows large.
They compare lines, not characters: each line is hashed to an integer first, and the
algorithm runs on the integers. The same engine sits behind code review views, merge tools,
`patch` files and the diffs that coding agents show before applying an edit.
