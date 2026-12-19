## The idea

The median, the 90th percentile and the 99th percentile of a stream, of request latencies say, are
easy with all the values sorted. A stream may be too long to keep. A **quantile sketch** keeps a
few dozen items, each standing for many, and answers rank queries approximately.

This sketch keeps items in **levels**, drawn as rows of the plane **sketch**: an item on level h
stands for 2^h items of the stream. Each level is a **compactor** that holds fewer than k items:

- A new item goes onto level 0.
- When a level reaches k items it is **compacted**: sorted, and every other item kept, starting
  from position 0 or position 1 chosen at random (the variable `compaction`). The other half is
  discarded (marked, then removed) and the kept half moves up a level, where each item now weighs
  twice as much.
- To answer a query, list every stored item with its weight in order of value, and walk along
  adding up weights until the running total reaches the wanted fraction of n.

The chart **memory** shows the point: the stream grows on a straight line, the sketch saws up and
down and stays small. After 40 items, 8 are stored. At the end three queries, p50, p90 and p99,
draw the **sketch answer** and the **exact answer** as vertical lines, and the caption compares the
item's rank in the sketch with its rank in the stream.

This is the compactor idea of the KLL sketch (Karnin, Lang and Liberty, 2016) in its simplest form:
every level has the same capacity k. The real KLL sketch gives the lower levels geometrically
smaller capacities, which saves memory; the mechanism and the error argument are the same.

## Why it works

Take any value y and count the stored weight at or below it. Inserting an item adds weight 1 at
the right place, so only compactions can make that count wrong. A compaction of level h sorts its
items; say j of them are at most y. Keeping every other item from position 0 keeps ⌈j/2⌉ of those
j, each now worth 2·2^h; from position 1 it keeps ⌊j/2⌋. Either way the weight at or below y
changes by 0 when j is even and by exactly ±2^h when j is odd. So **one compaction at level h moves
any rank by at most 2^h**, and the sum of 2^h over all compactions so far, the variable `rank error
bound`, bounds the error of every rank, for every stream, in every order. Compaction also keeps the
total weight equal to n.

The random start makes the sign of each ±2^h a coin flip, so the errors mostly cancel and the
typical error is about the square root of the sum of squares rather than the sum.

- **40 values in random order, k = 8**: 5 compactions on level 0, 2 on level 1, 1 on level 2: the
  bound is 5 + 2·2 + 4 = 13. The ranks found are off by 3, 1 and 1.
- **The same values sorted**: the order changes nothing in the argument, and the errors are 4, 1
  and 1. Sorted input defeats some summaries that assume a random order, such as sampling the first
  items or t-digest's clustering; this bound does not depend on the order.
- **Always keeping the first of each pair** removes the coin: every odd j now pushes the rank the
  same way, upwards. The p90 and p99 answers fall to 798, ranked 40 by the sketch and 30 in the
  stream, off by 10 of the possible 13.
- **k = 4**: 4 items are stored instead of 8, but there are 18 compactions, the last on level 3,
  and the bound grows to 36: p90 is off by 9.

## Cost

| | |
|---|---|
| Insert | O(log k) amortised: a level is sorted once for every k items that reach it, and each level receives half as many as the one below |
| Space | fewer than k items per level, about log₂(n / k) levels |
| Query | sort the m stored items, O(m log m), then one pass |
| Rank error | at most the sum of 2^h over the compactions, about n·log₂(n/k)/k here; with random offsets typically much less |

The full KLL sketch, with shrinking capacities, needs about (1/ε)·√log(1/δ) items for rank error ε·n
with probability 1 − δ, which is optimal. With ε = 1% that is a few hundred items for any n.

## Pitfalls

- **Rank error, not value error.** The guarantee is about positions in the sorted stream. Where
  values are sparse (the top of a latency distribution), a small rank error can be a large jump in
  value: p99 here is 990 by the sketch and 991 exactly, but p90 with fixed offsets is 798 against
  906.
- **High percentiles of a short stream.** p99 of 40 items is the 40th, the maximum. The sketch
  answers with whichever heavy item comes last, which may stand for 8 items at once.
- **Deterministic offsets.** Without the coin the errors add up in one direction. Use a random
  start, or alternate deliberately.
- **Odd capacities.** With k odd, a compaction cannot halve the level, and the total weight drifts
  from n. Keep k even, as here.
- **Merging.** Two sketches with the same k merge by concatenating levels and compacting; sketches
  built with different capacities need care.

## In practice

Quantile sketches report the latency percentiles of services and databases, and estimate the
split points for sorting and partitioning large data sets. The Greenwald-Khanna sketch (2001)
gives a deterministic guarantee; compactors of equal capacity, as here, go back to Manku,
Rajagopalan and Lindsay (1998) and Agarwal and others (2012); KLL (2016) is the space-optimal
randomized refinement, and the Apache DataSketches library implements it. t-digest is a different, cluster-based sketch, accurate
at the extremes in practice but without a worst-case bound.

[Reservoir sampling](../../mathematics/reservoir-sampling/) keeps a uniform sample instead, which
gives quantiles with error about n/√s for a sample of s items, without a deterministic bound.
The [Count-Min sketch](../count-min-sketch/) answers "how often?" where this answers "what rank?".
