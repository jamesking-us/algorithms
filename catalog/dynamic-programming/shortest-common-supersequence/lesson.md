## The idea

A **supersequence** of a string contains it as a subsequence: its characters appear in order,
though not necessarily together. `CABAC` is a supersequence of both `ABAC` and `CAB`. The
problem is to find the shortest string that is a supersequence of two given strings.

Gluing the two strings together always works, but wastes characters. A character the strings
share can be written once and serve both, provided the shared characters keep their order in
both. The most that can be shared is a longest common subsequence (LCS). So the shortest common
supersequence has length `len(a) + len(b) − LCS`, and it is built by writing the LCS once and
fitting every other character of each string around it.

The table here holds LCS lengths, but over **suffixes**: the cell in row `i`, column `j` is the
length of a longest common subsequence of `a` from position `i` on and `b` from position `j` on.
The last row and column stand for an empty suffix and hold zeros. The table fills from the
bottom-right corner, and its top-left cell is the LCS of the whole strings.

Suffixes make the second step a walk forward from the top-left corner, writing the answer from
left to right as it goes:

- If the next characters of `a` and `b` are equal, write it once and move on in both. It turns
  orange in `a`, in `b` and in `result`.
- Otherwise write the character whose string keeps the longer common subsequence ahead: if
  skipping `a[i]` loses nothing (the cell below is at least the cell to the right), write `a[i]`
  and move down; otherwise write `b[j]` and move right. It turns blue in its own string.
- When one string runs out, write the rest of the other.

## Why it works

Every character of `a` and `b` is written exactly once, except the shared ones, which serve
both strings at once. So the result is a supersequence of both, and its length is
`len(a) + len(b)` minus the number of shared characters. The walk follows the table, so it
shares exactly as many characters as the LCS: it steps diagonally only on a match, and it only
leaves out a character when the table shows that leaving it out costs no common character.

It cannot be shorter. In any common supersequence, mark for each character of `a` and of `b`
where it appears. Positions used by both strings spell a common subsequence, so at most LCS of
them are shared, and the supersequence has at least `len(a) + len(b) − LCS` characters.

In **AGGTAB and GXTXAYB** the LCS is `GTAB`, of length 4, so the answer has 6 + 7 − 4 = 9
characters: `AGGXTXAYB`. In **Nothing in common** the LCS is empty and the answer is the two
strings one after the other.

## Cost

`(n + 1)(m + 1)` cells and a walk of at most `n + m` steps: **O(nm)** time and space. The
length alone can be found in `O(min(n, m))` space, but writing the supersequence needs the
whole table, or Hirschberg's divide-and-conquer.

## Pitfalls

- **Writing the LCS alone.** The LCS is the part written once, not the answer.
- **Choosing the wrong character when they differ.** The character to write is the one whose
  skipping keeps the LCS ahead intact. Picking the other one at a tie is fine; picking against
  the table loses a shared character and makes the result longer.
- **Forgetting the tails.** When one string is used up, the rest of the other must still be
  written.
- **More than two strings.** With three or more strings the table grows to one dimension per
  string, and in general the problem is NP-hard.

## In practice

Shortest common supersequences appear in planning, where two sequences of steps must be merged
into one plan that respects the order of both, and in bioinformatics, where reads of DNA are
assembled into a sequence that contains them all (there with overlaps, as a shortest common
superstring, a harder relative). The problem is also the standard illustration that a second
problem can be solved by reading the table of a first one, here the LCS table, differently.
