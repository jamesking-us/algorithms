## The idea

End the text with a **sentinel** `$`, a character that occurs nowhere else and sorts
before every letter. Write down every rotation of it, sort the rotations, and keep only
the **last** column. That column is the Burrows-Wheeler transform.

On screen, the table `order` holds the start of each rotation as an insertion sort puts
them in order, comparing two rotations character by character around the end of the text.
Then each rotation is written out as `row 0`, `row 1`, … and its last character goes to
`last`. For **banana: the sorted rotations and their last column** the rows are `$banana`, `a$banan`, `ana$ban`, `anana$b`,
`banana$`, `na$bana` and `nana$ba`, and the transform is `annb$aa`.

The last column of a row is the character that comes *before* the row's first characters
in the text. Rows that start with the same context are next to each other after sorting,
and in real text the same context is usually preceded by the same few characters. So the
last column has long runs: `ipssm$pissii` for **mississippi: runs of s and i in the last column**, and `ccc$aaabbb` for
**abcabcabc: a periodic text becomes three runs**. Runs are what **move-to-front** and **run-length encoding** turn into
something an entropy coder compresses well.

## Why it works

The transform keeps everything needed to undo it. The **first** column is the last
column sorted, so the table `counts` rebuilds it: row `count` counts each character in
`last`, and row `next` starts at the number of rows that begin with a smaller character.

The key fact is the **LF mapping**. Turn the rotation in row `j` one step right: it now
starts with row `j`'s last character. Turn every row that ends in the same character `c`:
each becomes `c` followed by the rest of its rotation, so they are ordered by what comes
after the `c`, which is the order the rows were already in. So the `k`-th `c` in the last column belongs
to the `k`-th row that starts with `c`. Handing out the rows of each character's block in
order, with `next` as the counter, fills the table `lf`.

Row 0 is the rotation that starts with `$`, so its last character is the last letter of the
text. `LF[0]` is the row that starts with that letter, and its last character is the
letter before it. Following `lf` from row 0, with the pointer `row` on `last`, spells the
text from its end; each character goes in front of the **decoded** list.

## Cost

| Input | Length with `$` | Character comparisons to sort | Transform |
|---|---|---|---|
| **banana: the sorted rotations and their last column** | 7 | 25 | `annb$aa` |
| **mississippi: runs of s and i in the last column** | 12 | 72 | `ipssm$pissii` |
| **abcabcabc: a periodic text becomes three runs** | 10 | 60 | `ccc$aaabbb` |

The insertion sort of rotations shown here takes O(n²) rotation comparisons, each up to
O(n) characters: O(n³) in the worst case, and about O(n²) on typical text. It is meant to
be watched, not used. Real implementations sort the rotations through a **suffix
array**, which the sentinel makes equivalent: O(n log n) with prefix doubling, or O(n)
with SA-IS. Inverting takes O(n + σ) time with the counts and the LF table.

## Pitfalls

- **Leaving out the sentinel.** Without it, a periodic text has equal rotations, and the
  inverse needs the index of the original row stored separately. bzip2 stores that index
  instead of adding a character.
- **A sentinel that is not unique or not smallest.** The LF argument and "row 0 holds
  the end of the text" both depend on it.
- **Sorting suffixes instead of rotations without a sentinel.** The two orders differ
  when one suffix is a prefix of another; `$` makes them agree.
- **Stable counting.** LF has to number equal characters top to bottom in both columns.
  Filling `next` in any other order breaks the inverse.

## In practice

bzip2 compresses blocks of up to 900 kB with this transform, then move-to-front,
run-length and Huffman coding. The same structure is at the heart of the **FM-index**,
which searches a compressed text by following LF backwards through the pattern. Read
aligners such as BWA and Bowtie use it to place billions of DNA reads on a genome that
fits in a few gigabytes of memory.
