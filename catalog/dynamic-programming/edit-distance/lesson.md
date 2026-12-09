## The idea

The **edit distance** between two strings, also called the Levenshtein distance, is the
fewest single-character edits that turn the first into the second. An edit inserts a
character, deletes one, or replaces one with another. `KITTEN` becomes `SITTING` in three:
replace `K` with `S`, replace `E` with `I`, insert `G`.

Fill in a table over prefixes. The rows are labelled with the characters of the first string
and the columns with those of the second. The cell in row `i`, column `j` holds the distance
between the first `i` characters of one string and the first `j` characters of the other.

The top row and the left column are known at once. Turning nothing into `j` characters takes
`j` insertions, and turning `i` characters into nothing takes `i` deletions.

Every other cell is filled from its neighbours:

- If the two characters match, copy the cell diagonally up and left. No edit is needed.
- If not, take one more than the smallest of three cells: the diagonal one (replace), the one
  above (delete) and the one to the left (insert).

The bottom-right cell is the distance between the whole strings.

## Why it works

With `D[i][0] = i` and `D[0][j] = j`:

`D[i][j] = D[i−1][j−1]` if the characters match, otherwise
`1 + min(D[i−1][j−1], D[i−1][j], D[i][j−1])`.

Look at what a shortest list of edits does with the last character of each prefix. There are
only three possibilities. The two last characters are lined up with each other, kept if they
are equal and replaced if not, and the rest costs `D[i−1][j−1]`. Or the last character of
the first prefix is deleted, and the rest costs `D[i−1][j]`. Or the last character of the
second is inserted, and the rest costs `D[i][j−1]`. The cheapest of the three is the answer.

When the characters match, lining them up is free, and it is never worse than the other two
options because neighbouring cells differ by at most 1. So the diagonal cell can be copied
without looking at the others.

To recover the edits, walk back from the bottom-right cell to the top-left, each time moving
to the neighbour the value came from. A cell where an edit was made turns orange; a cell
where the characters matched turns blue. An orange diagonal step is a replacement, a step up
is a deletion and a step left is an insertion. Count the orange cells: there are exactly as
many as the distance.

## Cost

There are (n + 1)(m + 1) cells and each takes constant work: **O(nm)** time and space,
whatever the strings contain. If only the distance is needed, two rows are enough, which cuts
space to O(min(n, m)).

## Pitfalls

- **The first row and column are not zeros.** They count up: 0, 1, 2, 3. A top row of zeros
  answers a different question: how close the first string is to some stretch of the second.
- **Off-by-one.** Row `i` stands for the first `i` characters, so it is compared with
  character `i − 1` of the string.
- **Swapping two neighbours costs 2.** `FORM` to `FROM` is two replacements here. The
  Damerau-Levenshtein distance counts a swap of adjacent characters as one edit, and needs
  one more case in the recurrence.
- **More than one shortest list of edits.** Which one the walk back finds depends on the
  order in which it tries the neighbours. This one prefers replacing, then deleting, then
  inserting.

## In practice

Spelling correction and "did you mean" suggestions rank candidates by edit distance. Speech
recognition is scored by the edit distance between word sequences. Aligning DNA and protein
sequences uses the same table with a different cost for each kind of edit.

Long inputs need refinements. When the distance is known to be small, only a band of cells
near the diagonal has to be filled. Bit-parallel versions compute a whole machine word of
the table in one step.
