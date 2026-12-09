## The idea

A **palindrome** reads the same forwards and backwards. A **subsequence** keeps some
characters of a string in their original order and drops the rest. The task is to find the
longest subsequence of a string that is a palindrome. In **BBABCBCAB** the answer has seven
characters, for example `BACBCAB`.

There are 2ⁿ subsequences, far too many to try. Instead, answer the question for every
substring, shortest first. The cell in row `i` and column `j` of the table holds the length
of the longest palindromic subsequence of the characters from position `i` to position `j`.
Rows and columns are both labelled with the string's characters, so the cell for a substring
sits in the row of its first character and the column of its last. Only the upper right half
is used.

The diagonal is filled first: one character is a palindrome of length 1. Then the table is
filled one diagonal at a time, for substrings of length 2, 3 and so on (the variable `length`
counts them), and the band over the string tiles shows the substring being decided. For each
one, compare its two end characters:

- **They match.** Both can be kept, wrapped around the best palindrome of what lies between
  them: the cell diagonally down and to the left, plus 2.
- **They differ.** They cannot both be the outer pair, so one of them goes. Take the larger
  of the cell below (drop the first character) and the cell to the left (drop the last).

The top right cell is the answer for the whole string.

## Why it works

Take a longest palindromic subsequence of `s[i..j]`. If `s[i] = s[j]`, some longest one
starts and ends with these two characters: if it did not use them, swapping its outer pair
for them gives one at least as long. What it holds between them is a palindromic subsequence
of `s[i+1..j−1]`, and it must be a longest one. If `s[i] ≠ s[j]`, the palindrome cannot use
both ends, so it lies entirely within `s[i+1..j]` or within `s[i..j−1]`.

So the recurrence is

`dp[i][i] = 1`, and for `i < j`: `dp[i][j] = dp[i+1][j−1] + 2` if `s[i] = s[j]` (with
`dp[i+1][j−1] = 0` when nothing lies between), otherwise `max(dp[i+1][j], dp[i][j−1])`.

Every cell read belongs to a shorter substring, so it is on an earlier diagonal and already
filled.

To recover the palindrome, walk back from the top right cell. Where the ends match, keep both
(orange in the table and on the tiles) and step diagonally inwards, down and to the left.
Otherwise step to whichever neighbour holds the larger value (blue in the table) and drop the
character left behind (grey on the tiles). The kept characters, read in order, are the answer.
In **RACECAR, already a palindrome** every pair of ends matches, so the walk is one straight
diagonal from the corner to the middle; in **No character repeats** it never finds a pair, and
the answer is a single character.

## Cost

There are n(n + 1)/2 cells and each takes constant work: **O(n²)** time and space. Only the
previous two diagonals are needed to compute the next, so the length alone needs O(n) space.

## Pitfalls

- **Subsequence is not substring.** The longest palindromic *substring* must be contiguous;
  `CHARACTER` has `CARAC` as a subsequence but no palindromic substring longer than three. That
  problem has its own algorithms, such as Manacher's.
- **Fill by length, not by row.** A cell needs the cells below it and to its left. Filling row
  0 first would read cells that do not hold answers yet.
- **Two equal neighbours.** When the ends match and nothing lies between them, the answer is
  2; there is no inner cell to read.

## In practice

The longest palindromic subsequence of `s` is the longest common subsequence of `s` and its
reverse, so an LCS routine gives the length directly. The interval form shown here is the
template for a family of problems over substrings or ranges: matrix-chain multiplication,
optimal binary search trees and RNA secondary structure prediction, where bases pair up much
as matching ends do here.
