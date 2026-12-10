## The idea

A grid of letters hides a word if the word can be traced through it one letter at a time,
each step moving to the cell above, right, below or left, and no cell used twice. The search
tries every cell as the start. From a cell whose letter matches the next letter of the word,
it tries the four neighbours in turn, going as deep as the letters allow. When it gets stuck it
backs up one letter and tries the next neighbour there.

The grid is drawn as one text per row, stacked so that the columns line up. Each comparison of
a grid letter with a letter of the **word** flashes both. A cell on the current path is marked
as on the path, and so is the letter of the word it matched. When the search backs out of a
cell the cell is unmarked, and the word letter with it. The call stack shows one
`search(row, col, i)` frame for each letter matched so far.

In **ABCCED** the first start works straight away: A, B, C along the top, then down to C,
down to E and left to D. Six frames, nine comparisons. In **SEE** the S in row 1, column 0
has no E beside it, so the search abandons it and finds S, E, E on the right-hand side.

## Why it works

The mark is what enforces "no cell used twice": a marked cell is never offered as a neighbour.
Unmarking on the way back is what makes the search complete. A cell that failed on one path
may be exactly what a different path needs, so it must be free again once the path that used
it is abandoned.

Every possible path is a sequence of choices (start cell, then one of at most four
neighbours, then one of at most three, since one neighbour is where it came from), and the
search tries them in a fixed order, abandoning a path as soon as a letter does not match. So it
finds a path if one exists.

**ABCB** shows the mark at work: after A, B, C the only B next to the C is the one already on
the path, so the search fails there, backs all the way out, and finds no other start.

## Cost

For a word of length `L` in an `r × c` grid, each start can branch into four cells and then
three at every later step, so the worst case is `O(rc · 4 · 3ᴸ⁻¹)`. Mismatches usually stop
paths after a letter or two. The worst case needs many equal letters: **AAAAB in a grid of
As** wanders through 21 frames before the last row's B completes the word.

Memory is `O(L)` for the path and the stack, plus a mark per cell.

## Pitfalls

- **Forgetting to unmark.** A path that is abandoned leaves its cells blocked, and later
  starts miss words that use them.
- **Marking before checking the letter.** Mark only once the cell matches, and unmark on every
  way out of the call, including the one where the word is not found.
- **Running off the edge.** The bounds check must come before the grid is read.
- **Searching for many words.** Running the search once per word repeats the same walks. A trie
  of all the words, walked together with the grid (the Boggle solver approach), shares the
  common prefixes and prunes paths that start no word.

## In practice

This is the standard exercise in grid backtracking, and the solver for word games such as
Boggle. The pattern of marking a cell on the way in and restoring it on the way out is the
same one used for finding simple paths in graphs, for Hamiltonian paths and for the knight's
tour; many implementations overwrite the cell with a sentinel such as `#` instead of keeping a
separate set of marks, and write the letter back when they return.
