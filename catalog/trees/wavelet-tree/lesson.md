## The idea

Given a sequence of small integers (an alphabet of `σ` symbols), a wavelet tree answers
questions about any range of positions without scanning it: how many times does `c` occur in
positions `lo..hi` (**rank**), and what is the `k`-th smallest value there (**quantile**, with
the median as a special case). Both take `O(log σ)` steps, whatever the length of the range.

The tree splits the alphabet in half at each level, by one bit of the values, the most
significant first. The root holds the whole sequence. Values whose bit is 0 go to the left
child and values whose bit is 1 go to the right, each side keeping its order. Each child splits
its half by the next bit, and so on, until every leaf holds a single value.

The table `levels` stores the tree level by level, as most implementations do:

- `level d` is the sequence as level `d` holds it. Every node of the level is a contiguous
  stretch, left child before right. `level 0` is the input; the last level is the values in
  sorted order.
- `bits d` holds each value's bit at level `d`: which way it goes.
- `ones d` counts the 1s in `bits d` before each position. With it, the number of 1s (and so of
  0s) in any stretch takes two reads.

Only the bits and the counts are needed to answer queries. The `level` rows are shown so that
you can see where each value goes; a real wavelet tree does not store them.

## Why it works

Every node keeps its values in their original order. So the values in positions `l..r` of a
node that go left form a contiguous stretch of the left child, and those that go right form a
contiguous stretch of the right child. Where those stretches start follows from counting: the
0s before `l` in the node tell how far into the left child the range begins, and the 1s before
`l` tell how far into the right child. Each count is a difference of two `ones` entries, so the
range can be followed from level to level in `O(1)` reads per level. The marked cells show the
range at each level.

**k-th smallest.** Count the 0s in the range at this level. Values with bit 0 are smaller than
all values with bit 1, so if `k` is at most that count, the answer is among them: go left. If
not, skip them: subtract the count from `k` and go right. Each step fixes one bit of the
answer. **The 4th smallest of eight positions, then the median of all twelve** shows both
choices; the panel shows `k` as it shrinks.

**Rank of c.** Follow `c`'s own bits: at each level keep only the part of the range whose bit
matches. At the bottom, the stretch that is left is exactly the copies of `c` in the original
range, and its length is the answer. **How many 6s, 3s and 5s: follow one value's bits down**
runs three such queries; the last one, for 5, finds none, and the range shrinks to nothing on
the way.

## Cost

| Operation | Time |
|---|---|
| Build | O(n log σ) |
| rank, k-th smallest, count in a value range | O(log σ) |
| Read the value at a position | O(log σ) |
| Memory | n log σ bits, plus the counts |

Here the counts are stored for every position, which is simple but takes `O(n log σ)` words.
Succinct implementations store them only every 64 or 512 positions and count the bits in
between with a population-count instruction, so the whole structure is close to `n log σ` bits:
no bigger than the sequence itself. **An alphabet of four: two levels** shows that the depth
depends only on `σ`.

## Pitfalls

- **Mixing up the two counts.** Positions in the left child come from counting 0s, positions in
  the right child from counting 1s, and both are relative to the start of the current node, not
  of the level.
- **Ranges as both ends included.** The counts are cleanest for half-open ranges `[l, r)`:
  convert `lo..hi` to `[lo, hi + 1)` at the start, as this implementation does.
- **k from 0 or from 1.** Here `k = 1` is the smallest. Off by one gives the neighbour of the
  answer, which is hard to spot by eye.
- **Alphabets that are not powers of two.** Round `σ` up, or split each node at the middle of
  its alphabet range rather than by a bit.
- **Large alphabets.** For values up to 10⁹, map them to their ranks among the values first, so
  that `σ ≤ n`.

## In practice

Wavelet trees, introduced by Grossi, Gupta and Vitter in 2003, are a core part of compressed
text indexes: an FM-index can use one over the Burrows-Wheeler transform of a text to count
and locate patterns in space close to the compressed size of the text. (The read aligners BWA
and Bowtie, with an alphabet of four letters, store counts at regular intervals instead.) The
**wavelet matrix**, a variant that does not keep the nodes of a level in tree order, is
simpler to implement for large alphabets; libraries such as SDSL offer both. In competitive
programming, a wavelet tree answers "k-th smallest in a range" and "how many values below x in
a range" in `O(log σ)` per query, which otherwise needs a persistent segment tree or a merge
sort tree.