## The idea

How often has each item of a long stream occurred: each search term, each network address,
each word? A hash map from item to count answers exactly, but it needs an entry for every
different item, and a stream can hold more different items than there is memory for.

A **Count-Min sketch** answers approximately from a table whose size is chosen in advance
and never grows. It does not store the items at all. The table `counters` has **d rows** and
**w columns**, every cell a counter that starts at zero (drawn empty). Each row has its own
hash function, which sends an item to one column of that row. Here the rows are called `h1`,
`h2` and `h3`, and row r computes `((A[r] × code + B[r]) mod p) mod w` from a number made
from the letters of the word, with a different multiplier `A[r]` for each row.

- **add(item)**: in every row, add one to the item's counter. That is d counters, the
  highlighted cells; the variable `hash` lists their columns.
- **estimate(item)**: read the same d counters and answer with **the smallest**.

In **A stream with a few heavy items**, eighteen words go into a table of 3 × 8. `cat` goes
to columns 3, 4 and 0 every time it comes, six times in all. At the end its three counters
hold 6, 6 and 13, and the estimate is `min(6, 6, 13) = 6`, which is right. The 13 is too
large because `dog` and `owl` happen to use column 0 of row `h3` as well: 6 + 4 + 3.

## Why it works

A counter is never decreased, and every occurrence of an item adds one to each of its d
counters. So **each of an item's counters is at least its true count**. Whatever else a
counter holds was put there by other items that hash to the same column of that row, and
that can only make it larger. Hence two facts:

- **The estimate is never too low.** It is the smallest of d numbers, each at least the
  truth.
- **Taking the minimum throws away the worst collisions.** Row `h3` over-counts `cat` by 7,
  and it does not matter, because rows `h1` and `h2` are clean. The estimate is exact as
  soon as *one* row has no collision. **Collisions in two rows, but one clean counter** shows
  it on a smaller stream: `cat` shares a counter with `cow` in `h1` and with `gnu` in `h2`,
  but has column 0 of `h3` to itself, and `min(4, 4, 3) = 3` is its true count.

The estimate is too high only when the item is unlucky in **every** row. In **A collision in
every row**, `cat` was added twice, but it shares with `cow` in `h1`, with `gnu` in `h2` and
with `dog` in `h3`: all three counters hold 3, and so does the estimate. The same input
asks about `yak`, which was never added: its three counters belong to other words and hold
3, 1 and 1, so the sketch says 1. A Count-Min sketch cannot say "never seen" unless one of
the counters is still zero, as it is for `elk` at the end of the input with the clean
counter.

This is why the rows need **different** hash functions. If two rows sent the same items to
the same columns, the second row would repeat the first row's collisions and the minimum
would gain nothing.

How wrong can it be? Say the stream has N items in all. In one row the other items spread
their N occurrences over w columns, so the counter of the item asked about holds about N/w
too much on average. It can be far above the average in one row; it is unlikely to be so in
all d. With good hash functions, w = ⌈e/ε⌉ columns and d = ⌈ln(1/δ)⌉ rows guarantee that
the estimate is within ε·N of the truth with probability at least 1 − δ. For example 272
columns and 5 rows, 1 360 counters, give an error below 1% of the stream length 99.3% of
the time, however many different items the stream holds.

## Cost

| | |
|---|---|
| add | O(d): one hash and one counter in each row |
| estimate | O(d) |
| Space | d × w counters, fixed when the sketch is created |
| Error | never below the truth; above it by more than ε·N with probability at most δ, for w = ⌈e/ε⌉ and d = ⌈ln(1/δ)⌉ |

Neither the number of different items nor the length of the stream appears in the time or
the space. The price is the error, and it is an error in proportion to the **whole stream**,
not to the item's own count.

## Pitfalls

- **Light items are the ones that suffer.** An error of a few occurrences is nothing to
  `cat` with its 6 and a great deal to an item seen once. In the heavy-items input `hen`
  occurs once and is reported as 2, twice the truth. Use the sketch to find and measure the
  heavy items; do not trust it for the rare ones.
- **Too narrow a table.** **The same stream in a narrower table** repeats the eighteen
  words with 4 columns instead of 8. Now `cat` and `dog` fall in the same column in all
  three rows; the sketch cannot tell them apart and reports 10 for each, the sum of their
  true counts 6 and 4. Width buys accuracy; rows only buy the confidence that the accuracy
  is reached.
- **Rows that are not independent.** Hash functions that differ too little collide on the
  same pairs of items, and the extra rows are wasted. The multipliers `A[r]` here are large
  so that the product wraps round the modulus many times; with small ones the rows of this
  table came out as near copies of each other.
- **Reading an estimate as a membership test.** `yak` is reported as 1 without ever having
  been added.
- **Removing items.** Subtracting one from each counter works only for items that really
  were added that often; otherwise counters go below what the other items put in, and the
  "never too low" guarantee is lost.
- **Counter overflow** on a very long stream, if the counters are small.

## In practice

Count-Min sketches (Cormode and Muthukrishnan, 2003) sit in network monitors that look for
the addresses sending the most traffic, in databases that estimate how many rows a query
will match, and in stream processors and caches that need to know roughly how popular a key
is without keeping a count per key; Redis offers one as a data type. Paired with a small
heap of the largest estimates seen so far, it reports the "heavy hitters" of a stream in
one pass.

Two sketches of the same shape and the same hash functions can be **added cell by cell** to
give the sketch of the two streams together, so counting can be split over many machines.
A common refinement, the conservative update, raises only those of the d counters that are
equal to the current minimum, which lowers the error at no cost in space. The
[Bloom filter](../bloom-filter/) is the same picture with one row of bits instead of
several rows of counters: it answers "seen at all?" where this answers "seen how often?".
