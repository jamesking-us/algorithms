## The idea

A **subsequence** keeps some characters of a string in their original order and drops the
rest. `GTAB` is a subsequence of `AGGTAB`. The task is to find the longest one that two
strings share.

Trying every subsequence is hopeless: a string of length n has 2ⁿ of them. Instead, fill in
a table. The cell in row `i`, column `j` holds the answer to a smaller question: how long is
the longest common subsequence of the first `i` characters of one string and the first `j`
characters of the other?

Each cell is filled from cells already known:

- If the two characters match, the answer is one more than the cell diagonally up and left.
- If not, one of the two characters is no use, so take the better of the cell above and the
  cell to the left.

The bottom-right cell is the answer for the whole strings.

## Why it works

Look at the last characters of the two prefixes. If they are equal, some longest common
subsequence ends with that character, and what comes before it is a longest common
subsequence of the two prefixes with that character removed. If they differ, they cannot
both be the last character of the answer, so at least one can be dropped.

Either way the problem reduces to strictly smaller prefixes, and those are filled in earlier
rows or earlier in the same row.

To recover the subsequence itself, walk back from the bottom-right cell. On a match, take
the character and step diagonally. Otherwise step to whichever neighbour holds the same
value. The highlighted cells trace that walk.

## Cost

There are (n + 1)(m + 1) cells and each takes constant work: **O(nm)** time and space. If
only the length is needed, two rows are enough, which cuts space to O(min(n, m)).

## Pitfalls

- **Subsequence is not substring.** A substring must be contiguous; that is a different
  table with a different rule.
- **Off-by-one.** Row `i` stands for the first `i` characters, so it is matched against
  character `i - 1` of the string. Row 0 and column 0 are the empty prefix.
- **More than one answer.** Several subsequences can share the longest length. Which one the
  walk back finds depends on how it breaks ties.

## In practice

This table is the core of `diff`, of version control merges and of DNA sequence alignment.
Production tools use refinements such as Myers' algorithm, which is much faster when the two
inputs are mostly the same.
