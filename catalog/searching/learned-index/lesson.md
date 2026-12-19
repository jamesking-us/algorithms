## The idea

An index over a sorted array answers one question: at which slot is this key? A search tree answers
it by comparing. A **learned index** answers it by **predicting**: it fits a model of slot against
key, and the model's output is a guess at the slot. The simplest model is a straight line,

    slot = slope * key + intercept

fitted by least squares to the points (key, slot). The `positions` plane shows those points, one per
stored key, and the **Fitted line** through them.

A guess is not an answer, so the index records how wrong the line can be. After fitting, it runs
every stored key through the line and keeps the largest miss, in slots: the **max error** column of
the `models` table. The two **Error bound** lines on the plane are the fitted line moved up and down
by that much, and every point lies between them. A lookup then:

1. predicts a slot (the `predicted` pointer on the `keys` array);
2. binary-searches only the window from `predicted - error` to `predicted + error`.

Each lookup on screen is done twice or three times so that the costs can be compared: by ordinary
binary search over the whole array, by the one line, and, when there are two stages, by the
two-stage model. The `probes` variables count the keys each method has looked at so far.

The **two-stage** model keeps the first line only to choose one of four second-stage lines
(**Second-stage line**, the rows `leaf 0` to `leaf 3`), each fitted to the keys the first line sends
to it and each with its own error bound. The points are coloured by leaf.

## Why it works

The error bound is measured, not estimated: for every key that was in the array when the line was
fitted, the true slot is within `max error` of the prediction, so the window cannot miss it. For a
key that is not stored, the window may be anywhere, and the search correctly finds nothing: the
array is sorted, so if the key were stored the window would contain it.

- **near-uniform**: twenty keys spread fairly evenly. The line is never more than one slot out, so
  each window is three slots wide. Four lookups cost 7 probes with the line and 16 by binary search.
- **clustered**: keys in four clumps. One line through all of them is up to six slots out. Each of
  the four second-stage lines covers one clump and is exact, with error 0: the window is a single
  slot. The totals after four lookups are 16, 11 and 4 probes.
- **outlier**: nineteen small keys and one of 100000. Least squares bends the line towards the far
  point; the error is nine slots and the window covers 19 of the 20 slots. The model costs as much as
  the search it was meant to replace: 13 probes each.
- **insert**: the key 30 is inserted, and every later key moves up one slot. The line still
  describes the old positions. The lookup of 54, which the line found before, now fails although 54
  is in the array: its slot is marked **Stored, but missed**. Widening the bound by the number of
  inserts repairs it (each insert moves a key by at most one slot), and fitting the line again
  restores a tight bound.

## Cost

Fitting a line is one pass over the keys, O(n), and the model is two numbers and an error bound,
whatever n is. A lookup is one multiplication and addition, then a binary search of a window of
2e + 1 slots: O(log e) comparisons, against O(log n) for the whole array. When the keys follow the
model closely, e is a small constant. When they do not, e approaches n and nothing is gained, as
**outlier** shows. A second stage costs one more prediction and buys a smaller e.

Inserts are the expensive part. A sorted array already pays O(n) to make room; the model pays again,
because its bounds are stale until it is refitted or widened.

## Pitfalls

- **Trusting the prediction without the bound.** The model's worth is the measured error; a window
  that is too small silently misses stored keys, which is what **insert** shows.
- **Inserts and the two-stage model.** Widening by one slot per insert is sound for a single line
  over the whole array. It is not sound for the leaves here: a new key at the edge of a leaf's range
  may be outside what the leaf was fitted on. This implementation refits the two-stage model after
  every insert and says so in a caption.
- **Outliers and skew.** Least squares minimises the average squared miss, but the cost is set by
  the worst miss. One far-off key is enough to spoil it.
- **Duplicate keys and rounding.** Predictions must be clamped to the array and rounded the same way
  when the bound is measured and when it is used.
- **Comparing fairly.** A model wins on memory touched, not on asymptotics: a B-tree's O(log n) is
  already small.

## In practice

The idea was proposed by Kraska and colleagues in 2018 as the "recursive model index": a small
hierarchy of models, each choosing the next, ending in a bounded search. Later designs (the
PGM-index, ALEX, RadixSpline) fit piecewise-linear models with a guaranteed maximum error, and leave
gaps in the array or keep per-segment buffers so that inserts do not invalidate the bounds. They are
strongest on large, read-mostly, sorted numeric data, where a model of a few kilobytes replaces
index pages that would not fit in cache.

What is on screen is the real mechanism at toy size: twenty keys, exact least squares, a measured
bound, and four leaves chosen by the first line. Nothing here measures time; the probe counts are
the honest comparison at this scale.

The prediction step is [interpolation search](../interpolation-search/) with a fitted line in
place of a line through the two ends. The structure it competes with is the
[B-tree](../../trees/b-tree/), whose inner nodes are also a model of where keys are, built from
comparisons.
