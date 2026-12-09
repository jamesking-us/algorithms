## The idea

A sequence is **bitonic** if it first strictly increases and then strictly decreases, like the
profile of a mountain. Either side may be empty, so a purely rising or purely falling sequence
counts. The task is to find the longest bitonic subsequence: keep some of the values, in their
original order, so that what is kept rises to a peak and then falls.

Whatever the answer is, it has a peak. Left of the peak it is an increasing subsequence that
ends at the peak; right of the peak it is a decreasing subsequence that starts there. The two
sides do not interfere, so each can be as long as possible on its own. That suggests two
passes of the longest-increasing-subsequence method:

- **rising**, filled left to right: `rising[i]` is the longest increasing subsequence ending at
  `a[i]`. For each `i`, the `i` pointer stays put while every earlier element is compared with
  it; any smaller one can be extended by `a[i]`.
- **falling**, filled right to left: `falling[i]` is the longest decreasing subsequence starting
  at `a[i]`, found the same way by comparing with every later element.

Then **bitonic**`[i] = rising[i] + falling[i] − 1` (the peak is counted in both). The largest
entry is the answer. Its peak is marked as the pivot in `a`, and the rest of the subsequence is
traced back through the links each pass recorded and marked as the answer.

## Why it works

`rising[i] = 1 + max(rising[j])` over all `j < i` with `a[j] < a[i]`, or 1 if there is none: an
increasing subsequence ending at `a[i]` is `a[i]` after an increasing subsequence ending at
some smaller, earlier value, and that one should be as long as possible. The `falling` pass is
the mirror image. A bitonic subsequence with peak `i` is one of each glued at `i`, and the two
halves use disjoint positions (before and after `i`), so the longest one with peak `i` has
length exactly `rising[i] + falling[i] − 1`. Trying every `i` as the peak finds the best.

## Cost

Each pass compares every pair of positions once, so the time is **O(n²)** and the space
**O(n)**. With the patience-sorting method for longest increasing subsequence, each pass takes
`O(n log n)` and so does the whole algorithm.

## Pitfalls

- **Counting the peak twice.** Without the `− 1` every answer is one too long.
- **Strict or not.** This version needs strictly rising and strictly falling values; equal
  neighbours end a side. A version that allows plateaus changes `<` to `≤` in one or both
  passes.
- **Assuming the answer is a mountain.** In **Only rising** the peak is the last value and the
  falling side is empty; in **A valley** the best is the rising half, `3, 4, 6, 8, 10`, which
  beats the falling half `9, 7, 5, 3` by one.
- **Ties.** In **Eight values** two peaks give length 6: `1, 11, 10, 4, 2, 1` and
  `1, 2, 10, 4, 2, 1`. This version keeps the leftmost peak.

## In practice

Bitonic sequences turn up in sorting networks (bitonic sort merges them), in signal processing
(a unimodal response), and in route planning where a road must climb to a pass and then
descend. More broadly, "solve the prefix problem from the left, the suffix problem from the
right, and combine at every split point" is a pattern that appears again in trapping rain
water, the best time to buy and sell a stock twice, and the maximum product of two
non-overlapping subarrays.
