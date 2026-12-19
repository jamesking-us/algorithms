## The idea

Attention turns a row of scores into weights with a softmax, then mixes the value rows by
those weights. Written out, the softmax of scores s1 … sn is

  p_i = exp(s_i) / (exp(s1) + … + exp(sn))

and the attention output is p1 · v1 + … + pn · vn. The textbook way to compute it takes
three passes over the scores: one to find the largest score m (so that every exponent
exp(s − m) is at most 1 and cannot overflow), one to add up the exponentials, and one to
divide and mix. Each pass needs the whole row.

The **online softmax** does it in one pass, a tile of scores at a time. It keeps three
running quantities:

- **m**, the largest score seen so far;
- **l**, the sum of exp(s − m) over the scores seen so far;
- **o**, the sum of exp(s − m) · v over the same scores, one number per value column.

When a tile brings a larger score, the earlier terms were computed relative to the old m
and are now too big by a factor exp(new m − old m). So l and o are multiplied by
**exp(old m − new m)**, a number below 1, and the new tile's terms are added relative to
the new m. At the end the output is o / l. Nothing ever needs the whole row at once.

What is real and what is a stand-in: the scores and the two-number value rows are small
whole numbers from the input, not the output of a model. The arithmetic is the real
algorithm, and at the end the result is compared with the ordinary two-pass computation.

On screen the *scores* row shows the current tile as a bracket. The table *running* gains
a row per tile with m, the rescale factor (a dash when there was none), l and the two
output sums; the last row holds o / l. The *weight* column of *values* is filled at the
very end, from the final m and l.

## Why it works

Every term in l and o has the form exp(s − m). Multiplying exp(s − m_old) by
exp(m_old − m_new) gives exp(s − m_new), exactly the term it would have been had m_new been
known from the start. So after every tile, l and o are what a two-pass computation would
have produced for the scores so far. The division at the end cancels the common factor,
which is why the final output does not depend on the tile size.

**Scores that rise: the maximum grows in every tile and the sum is rescaled each time**
takes the scores 1 to 12 in tiles of 4. The first tile sets m = 4. The second tile's
maximum is 8, so l and o are multiplied by exp(4 − 8) ≈ 0.02 before its terms are added;
the third tile does the same again. The final output matches the two-pass result to 12
decimal places.

**The largest score comes first: nothing is ever rescaled** puts 12 in the first tile.
Every later tile has a smaller maximum, the rescale column is all dashes, and the work is
exactly that of the two-pass method's second pass.

**Tiles of one score: a rescale at every new maximum** shows the extreme of small tiles:
the factor is applied each time a single score beats everything before it (3 → 4 → 5 → 9),
three times in all.

**A score of 1000: the naive exp overflows, the running maximum does not** is why the
maximum is subtracted at all. exp(1000) is about 10^434, far beyond the largest double
(about 1.8 · 10^308); a softmax that skipped the subtraction would compute
infinity / infinity. The online version meets 1000 in the second tile and multiplies the
first tile's sums by exp(5 − 1000), which is exactly 0 in a double: those terms really are
negligible next to exp(0). The output is the value row of the score 1000, as it should be.

## Cost

| Measure | Two passes (or three) | Online, tiled |
|---|---|---|
| Reads of the scores | 2 to 3 | 1 for the output, 1 more for the weights themselves |
| Arithmetic | n exponentials | n exponentials plus one per rescale |
| Memory | the whole row of n scores | one tile, plus m, l and o |

The extra work is one multiply of l and of each output number per rescale, at most one
per tile. In attention the row is the scores of one query against every key, and its
length is the length of the context, so not having to hold it is the whole point.

## Pitfalls

- **The weights still need a second pass.** One pass gives the output o / l, which is all
  attention needs. The individual probabilities need the final m and l, so they take a
  second read of the scores, as the *weight* column shows.
- **Start m with the first tile, not with 0.** Starting from 0 works only if no score is
  far below 0; with every score near −900 the terms exp(s − 0) underflow to 0 and l becomes
  0. Taking the first tile's maximum avoids that.
- **Rescale both l and o.** Rescaling only the sum gives weights that add up to 1 but an
  output mixed with stale factors.
- **A rescale factor can be 0.** That is correct, not an error: the earlier terms are below
  what a double can represent next to the new ones.
- **Rounding differs slightly from the two-pass result.** The sums are added in a different
  order; the agreement is to about 12 decimal places, not bit for bit.

## In practice

This is the trick inside tiled attention kernels. On a GPU the scores of a query against
thousands of keys do not fit in the small, fast on-chip memory, and writing them out to
main memory and reading them back costs more than the arithmetic. Splitting the keys and
values into tiles, keeping m, l and o per query in fast memory and rescaling as the tiles
stream past lets the whole attention step run without ever storing the full score matrix.
The same running-maximum idea is used to combine partial results computed on different
devices, and it is how a numerically safe log-sum-exp is computed over a stream. The topics
on self-attention and causal multi-head attention show what the scores and values are; the
key-value cache shows where the keys and values come from during generation.
