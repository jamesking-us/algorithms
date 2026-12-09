## The idea

Two recordings of the same word, spoken at different speeds, do not line up sample by sample.
Neither do two heartbeats, two gestures or two walks. **Dynamic time warping** compares two
series after stretching and squeezing time, so that the same shape is compared with the same
shape however fast each part went.

A warping matches samples of `a` with samples of `b` in order. It starts with the first of
each and ends with the last of each, and at every step moves on in `a`, in `b`, or in both. A
sample may be matched more than once while the other series moves on. The cost of a warping is
the sum of `|a[i] − b[j]|` over its matched pairs, and the DTW distance is the smallest cost.

The `cost` table has a row for each sample of `a` and a column for each sample of `b`; the
labels are the values. The cell in row `i`, column `j` holds the cheapest warping of the first
`i + 1` samples of `a` against the first `j + 1` of `b`:

`cost[i][j] = |a[i] − b[j]| + min(cost[i−1][j−1], cost[i−1][j], cost[i][j−1])`

The first row and column have only one way in, from the left or from above. The bottom-right
cell is the distance. A walk back along the cheapest neighbours marks the warping in orange,
and the chart joins each matched pair with an orange line: `a` is drawn above `b`.

## Why it works

The last pair of any warping is the last sample of each. The pair before it is one step back
in `a`, in `b`, or in both, and the warping up to there must itself be a cheapest one, or a
cheaper one could replace it. So each cell needs only the three cells before it.

**The same peak, a little later** shows the warping absorbing a delay. The first sample of `a`
is matched with the first three of `b`, and from there the two peaks line up exactly. The
whole distance, 2, comes from the tail, where `a` ends at 0 and `b` at 1. Compared sample by
sample, without warping, the two series differ by 24.

In **One series twice as slow** every sample of `a` but the last is matched with two of `b`, and the
distance is 0: the shapes are the same.

**Two peaks against one** cannot be warped away. Warping may repeat samples but never removes
one, so the second peak of `a` has to be matched with something low in `b`, at a cost of 6.

In **A peak against a dip** the best warping is the diagonal, and the distance, 9, is just
the difference at the middle sample. Warping does not help when the shapes differ.

## Cost

`n × m` cells, each taking constant work: **O(nm)** time and space. The distance alone needs
only two rows.

## Pitfalls

- **DTW is not a metric.** Two different series can be at distance 0, as **One series twice
  as slow** shows, and the triangle inequality can fail. Methods that rely on a metric, such
  as some nearest-neighbour indexes, cannot use it directly.
- **Pathological warpings.** With no limit, one sample may be matched with a long stretch of
  the other series. A band constraint such as the Sakoe-Chiba band allows only cells near the
  diagonal; it is also much faster.
- **Scale and offset.** The distance compares raw values. Series measured on different scales,
  or around different averages, are usually normalised first.
- **Ties in the walk back.** This walk prefers the diagonal, then a step up, then a step left.
  Other choices give other warpings of the same cost.

## In practice

DTW was developed for speech recognition in the 1970s, to match spoken words against
templates. It is now a standard distance for time series: classifying sensor readings and
gestures, aligning audio to a score, comparing signatures, and as the distance in
nearest-neighbour classification of time series, where it is hard to beat. Long series use
lower bounds (LB_Keogh) to skip most comparisons, and FastDTW or banded versions to approximate
the table.
