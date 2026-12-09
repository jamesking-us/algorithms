## The idea

The array is **sorted**. Instead of halving it, cut it into blocks of `step` elements and look
only at the **last element of each block**, jumping from block to block. As soon as a block
ends in a value that is not less than the target, the target can only be inside that block,
and a short linear scan from the block's start finds it or proves it absent.

The bright bars are the current block. The pointer `jump` leaps `step` places at a time, and
the last bar of every block it leaves behind turns grey. Then `scan` walks through the one
block that is left. The Variables panel counts `probes`, the elements read so far, next to
the `binary search probes` that binary search would need for the same target.

## Why it works

Two statements stay true while `jump` moves: **every block before the current one ends below
the target**, and so, because the array is sorted, **every element before the current block
is below the target**. Nothing that was skipped could have been the target.

When the jumping stops, the current block ends in a value at least as large as the target, so
everything after the block is at least that large too. If the target is anywhere, it is in
this block. The scan stops early at the first value larger than the target, because from
there on every value is larger.

## Cost

With blocks of `m` elements, there are up to `n / m` jumps and then up to `m` reads in the
scan. The total `n / m + m` is smallest when `m = √n`, which gives about `2√n` reads. Here
`n = 25`, so `step` is 5. The square root is computed by counting up, `r = 0, 1, 2, …`
while `(r + 1)² ≤ n`, so that every language agrees on it exactly.

| Input | Jump search | Binary search |
|---|---|---|
| **First element** | 2 | 4 |
| **Target inside the third block** | 7 | 4 |
| **Last element (every jump)** | 10 | 5 |
| **Not in the array** | 5 | 5 |

A target near the front can be cheaper than with binary search, as **First element** shows,
but the worst case is what counts: `√n` grows much faster than `log₂ n`. For a million
elements it is about 2000 reads against 20.

## Pitfalls

- **Running off the end.** The last block can be shorter than `step`; clamp its end to `n`.
  The jump loop must also stop when the blocks run out, which happens when the target is
  larger than everything.
- **Reading one element twice.** The scan starts at the block's first element and reaches the
  block's last element again, although the jump already read it. **Last element (every jump)**
  shows the extra read. A careful version scans only up to the element before.
- **Floating-point square roots.** `sqrt(n)` computed in floating point and then truncated can
  come out one too small for large perfect squares. An integer square root avoids that.
- **Unsorted input.** As with every search in this module, the answer is then meaningless.

## In practice

Jump search matters where moving backwards is expensive and moving forwards is cheap: it
steps back at most once, over one block. That fits data on tape, or a linked list that keeps
a few long-distance links. The same `√n` blocking appears elsewhere: skip lists keep express
lanes over a linked list, and square-root decomposition splits an array into `√n` blocks so
that range queries and updates both cost `O(√n)`. For a sorted array in memory, use binary
search.
