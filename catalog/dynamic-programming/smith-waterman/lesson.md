## The idea

Two sequences may be related only in part: a gene shared by two otherwise different genomes, a
domain shared by two proteins. A **local alignment** looks for the stretch of one and the stretch
of the other that line up best, and ignores the rest. The **Smith-Waterman** algorithm finds it.

The table is the one Needleman-Wunsch fills, with two changes.

1. **A floor of zero.** Each cell takes the best of the diagonal plus `match` or `mismatch`, the
   cell above plus `gap`, the cell to the left plus `gap`, and **0**. A zero means "start a new
   alignment after this cell": a stretch that scores below zero is never worth keeping as a
   prefix. The top row and left column are zeros for the same reason.
2. **The best cell anywhere.** The answer is not the bottom-right corner but the largest value
   in the table. On screen that cell is purple while the table fills, and the purple moves
   whenever a larger score appears.

The walk back starts at the best cell and follows the neighbours the scores came from, in orange,
until it reaches a cell holding 0. That is where the local alignment begins. The two lines on the
right spell it out.

## Why it works

The cell in row `i`, column `j` holds the best score of an alignment of a stretch of `a` ending
at `a[i]` with a stretch of `b` ending at `b[j]`, where the empty alignment counts as 0. The last
column of such an alignment is one of the three usual cases, and what comes before it is a best
alignment ending one step earlier, or nothing at all. So the recurrence with the zero covers
every case. Every local alignment ends somewhere, so the best of them is the largest cell.

**TGTTACGG and GGTTGACTA** is a standard example, with match 3, mismatch −3 and gap −2. The best
cell holds 13, and the walk back reads `GTT-AC` over `GTTGAC`: five matches and one gap.

**Alike in the middle, not at the ends** is the input that Needleman-Wunsch scored 3. The local
alignment is `AGTG` over itself, worth 8; the ends that dragged the global score down are simply
left out.

In **Nothing in common** no column ever scores above zero, the table stays all zeros, and the
answer is the empty alignment.

In **A motif that appears twice**, `TACG` occurs twice in the first string, and both copies
reach a score of 8. The purple cell moves only for a strictly larger score, so the first copy is
reported.

## Cost

Like Needleman-Wunsch, **O(nm)** time and space. The best score alone needs only two rows; the
alignment can be recovered in linear space with a Hirschberg-style refinement.

## Pitfalls

- **Positive mismatch or gap scores.** The method needs mismatches and gaps to cost something.
  If they score zero or more, alignments grow without limit and the result is global.
- **Stopping the walk back at the edge instead of at 0.** The alignment starts at the first
  zero, which may be anywhere in the table.
- **Only one alignment.** The best cell gives one local alignment. Finding several unrelated
  ones means clearing the cells used and repeating, as the Waterman-Eggert method does.
- **Expected scores.** Two random sequences always share some short local alignment. Whether a
  score is meaningful depends on the lengths and the scoring scheme; search tools report an
  expected number of chance hits (an E-value) for that reason.

## In practice

Smith and Waterman published the method in 1981. It is the exact standard for local alignment,
used directly for short queries and as the final step of faster heuristic tools. BLAST and FASTA
first look for short exact seeds shared by the query and the database, then extend only those,
because filling the full table against a whole database costs too much. Hardware versions on
GPUs and SIMD units fill many cells at once along the table's anti-diagonals.
