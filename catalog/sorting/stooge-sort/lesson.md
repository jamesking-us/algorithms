## The idea

To sort a range: if its last value is smaller than its first, swap them. Then, if the range
holds three or more values, sort its first two thirds, then its last two thirds, then its
first two thirds again, each by the same method. That is the whole algorithm, and it is
correct. It is also slower than bubble sort.

On screen, the range `part` is the stretch the current call sorts, and the call stack panel
shows the calls waiting for their recursive calls to finish, each with its `lo` and `hi`. The
**Calls** counter in the Operations panel counts every call so far. Start with **Four
values**: 13 calls, small enough to follow every frame.

## Why it works

Let `third` be a third of the range, rounded down, so that each "two thirds" holds at least
`2 × third` values and the two overlap by at least `third`.

1. After sorting the first two thirds, the largest `third` values of that part sit at its
   end, which lies inside the last two thirds of the range. So the `third` largest values of
   the whole range are now all in the last two thirds.
2. Sorting the last two thirds therefore puts those `third` values in their final places at
   the end of the range.
3. What is left, the first two thirds, holds everything else; sorting it finishes the job.

The overlap is what makes step 1 work: with halves instead of two thirds, a large value could
be stranded in the first half. The compare-and-swap of the two ends is the base case, for
ranges of one or two values.

## Cost

Each call on `n` values makes three calls on about `2n/3` values, so the number of calls
satisfies `C(n) = 3 C(2n/3) + 1`. Solving it gives `C(n) = Θ(n^(log 3 / log 1.5))`, and
`log 3 / log 1.5 ≈ 2.71`: worse than the `n²` of bubble sort.

| Values | Calls (each one comparison) | Bubble sort comparisons, worst case |
|---|---|---|
| 4 | 13 | 6 |
| 6 | 40 | 15 |
| 10 | 364 | 45 |
| 100 | 265,720 | 4,950 |
| 1,000 | 64,570,081 | 499,500 |

The order of the values makes no difference to the number of calls. Choose **Already sorted**:
40 calls and 40 comparisons, the same as **Random, 6 values** and **Reversed**, and not a
single swap. Nothing in the algorithm notices that a range is already in order. The inputs
here are tiny because the trace of ten values would already be 364 calls long.

## Pitfalls

- **Rounding the wrong way.** The two thirds must be rounded *up* (here: the range minus a
  third rounded down). Rounding them down can leave the parts too small to overlap by a full
  third, and the sort fails on some inputs.
- **Forgetting the base case.** Ranges of one or two values must stop after the
  compare-and-swap, or the recursion never ends.
- **Believing that a short correct algorithm is a good one.** Stooge sort is correct and
  takes five lines; it is still slower than bubble sort.

## In practice

Nobody uses stooge sort to sort. It is a classic exercise in proving a recursive algorithm
correct and in solving a recurrence with the master theorem: `a = 3` subproblems of size
`n/b` with `b = 3/2` give `n^(log_b a)`. (The name comes from the Three Stooges comedy act.)
Compare merge sort, which makes two calls on halves and does linear work to combine them,
for `n log n`.
