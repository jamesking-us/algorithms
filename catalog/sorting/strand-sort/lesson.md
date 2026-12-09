## The idea

Take the first value left in the input, then walk through the rest and take every value that
is at least as large as the last one taken. What you took is a **strand**: an increasing run,
though not a contiguous one. Merge the strand into the output, and repeat with whatever is
left until nothing is.

Here everything happens in two arrays. The values not yet taken stay at the front of `a`,
under the bracket `unsorted`; the sorted output grows at the back of `a`, under the bracket
`sorted`. The pointer `read` walks the unsorted part. A value that joins the strand is
written into `strand` below; a value that stays is moved down to close the gap, so the
unsorted part is packed at the front again when the walk ends. The Variables panel counts
the strands.

The values that left are exactly as many as the strand holds, so the free slots sit right
in front of the sorted part. The merge fills them from the left: it compares the next strand
value with the next sorted value and writes the smaller, until the strand is used up. The
rest of the sorted part is then already where it belongs.

## Why it works

A strand is increasing by construction, and the sorted part is increasing by induction, so
merging them gives one increasing run. Every pass takes at least the first value left, so the
unsorted part shrinks and the loop ends; when it is empty, every value has been merged.

The merge never overwrites a sorted value before reading it: the next free slot is always
`length - j` places in front of the next sorted value, where `j` strand values are placed.

## Cost

Each pass reads every value left, and the merge touches every value in the output, so with
`s` strands the cost is `O(n s)` reads and writes.

- **Already sorted** is a single strand: one walk, one merge into an empty output, `O(n)`.
- **Two interleaved rising runs** splits into exactly the two runs: two passes.
- **Random, 10 values** takes four strands, and `88, 64, 52, 30` is a decreasing run of
  four. That is no accident: a value can never join the strand of a larger value before it,
  so the number of strands is exactly the length of the longest decreasing subsequence. On
  random input that is about `2√n`, so the expected cost is `O(n√n)`.
- **Reversed** is the worst case: every strand is a single value, the largest one left. Each
  pass walks the whole unsorted part and moves all but one value down, so the cost is about
  `n²/2`, quadratic. The merges at least are cheap: each new value goes in front.

It needs a buffer as large as the input for the strand.

## Pitfalls

- **Comparing with the first value of the strand.** A value joins if it is at least as large
  as the **last** value taken, not the first.
- **Merging from the wrong end.** Filling the free slots from the right would overwrite sorted
  values before they are read; from the left, the gap in front always stays open.
- **Arrays versus lists.** Strand sort was designed for linked lists, where taking a value out
  and merging are just changes of links. On an array the packing and the merge cost moves.

## In practice

Strand sort is a teaching example more than a tool: its quadratic worst case and the cost of
moving values around an array rule it out for general use. It does find long increasing runs
without any setup, which is the same idea Timsort exploits far more efficiently with
contiguous runs, and on a linked list whose values arrive almost in order it is short and
fast.
