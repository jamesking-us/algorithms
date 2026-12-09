## The idea

A **substring** is a run of consecutive characters. The task is to find the longest one that
two strings share. `ABCDGH` and `ACDGHR` share `CDGH`.

The table has a row for each character of the first string and a column for each character
of the second, plus an empty row and column at the start for the empty prefix. The cell in
row `i` and column `j` answers a narrower question than the final one: how long is the
longest common run that **ends exactly** at character `i` of the first string and character
`j` of the second?

That question has a one-line answer:

- If the two characters differ, no common run ends here: write 0.
- If they match, the run that ended one step earlier in both strings grows by one: the cell
  diagonally up and to the left, plus 1.

Runs show up as diagonal streaks of 1, 2, 3, ... in the table. The longest common substring
ends at the largest number anywhere in the table, so the algorithm keeps track of the best
cell so far (pink) and moves the mark when a longer run appears. At the end the diagonal
that leads into the best cell turns orange: that is the substring.

## Why it works

A common run that ends at `a[i−1]` and `b[j−1]` and has length `k ≥ 1` consists of a common
run of length `k − 1` ending at `a[i−2]` and `b[j−2]`, followed by the matching pair. So

`dp[i][j] = dp[i−1][j−1] + 1` if `a[i−1] = b[j−1]`, otherwise `0`.

Every common substring ends somewhere, so the longest one is the maximum over all cells. The
answer is read off directly: it is the run of `longest` characters of the first string that
ends at the best cell's row.

In **A longer run turns up later** the best cell moves several times: `XYZ` is found first,
then `ABCD` grows past it. In **Two runs of the same length** `ABC` and `DEF` both reach 3;
the mark only moves for a strictly longer run, so the first one found is kept. In **Nothing
in common** the table is all zeros and the answer is empty.

## Cost

There are (n + 1)(m + 1) cells and each takes constant work: **O(nm)** time and space. Each
cell reads only its diagonal neighbour, so keeping the previous row is enough: O(m) space.

## Pitfalls

- **Substring is not subsequence.** The longest common *subsequence* may skip characters and
  takes the larger neighbour on a mismatch. Here a mismatch resets the count to 0, and the
  answer is the largest cell, not the corner cell.
- **The corner cell is not the answer.** It only says how long a common run ends at the last
  character of both strings.
- **Ties.** Several runs can share the greatest length. Which one is reported depends on the
  scan order and on whether ties replace the best.

## In practice

For long strings the table is too slow. A **generalized suffix tree** or a **suffix array**
with longest-common-prefix information finds the longest common substring in time linear in
the total length, and is how tools for plagiarism detection and genome comparison do it. The
table is still the clearest way to see the problem, and the right choice for short strings.
