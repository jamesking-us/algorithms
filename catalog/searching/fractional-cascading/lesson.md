## The idea

Suppose you have `k` sorted lists and are asked, again and again, for the first value at least
`x` in **every** list. Binary searching each list costs `k · log n`. Fractional cascading does
one binary search and then pays only a constant amount per list.

The trick is to give each list a little of the information in the list below it. Build
**augmented lists** from the bottom up:

- the bottom row is the last list as it is;
- each row above is its own list merged with **every second value of the row below**. Those
  values are **promoted copies**, and each one keeps a **bridge** down to the value it copies.

On screen each row of the graph `lists` is an augmented list, left to right. The trace first
shows the build: row by row, from the bottom, the promoted copies light up and their bridges
appear. The native values of each list stay plain.

Then each query runs, announced in the captions:

1. Binary search the **top row only** for the first value at least `x` (probes flash as
   `active`).
2. Follow the nearest bridge down. In the row below, the first value at least `x` is the
   bridge's end or **the one just before it**: one comparison decides.
3. In every row, the found position is marked `First value >= x`, and the first **native**
   value at or after it, the answer for that row's own list, is marked `Answer` and written
   into the table `answers`.

## Why it works

Take a row and the row below it, and let `q` be the position, in the lower row, of the first
value at least `x`. In the upper row, every value before the found position `p` is smaller than
`x`, and every value from `p` on is at least `x`. Let `d` be the end of the first bridge at or
after `p`. That promoted copy is at least `x`, so `q <= d`. The promoted copy before it came from
position `d − 2` of the lower row (every second value was promoted), and it sits before `p`, so
it is smaller than `x`, and `q > d − 2`. Hence `q` is `d − 1` or `d`, and one comparison tells
which. If no bridge follows `p`, the same argument works with `d` set to the end of the lower
row.

The answer for each row's own list follows from the same order: the natives at or after `p` are
exactly the list's values that are at least `x`, so the first of them is the answer, or there is
none.

## Cost

Each row is at most its own list plus half of the row below, so the rows' sizes add up to at
most twice the total size of the lists: `O(N)` space for `N` values in all, built in `O(N)` time.
A query costs one binary search in the top row, `O(log N)`, plus `O(1)` per further row:
`O(log N + k)` in all, against `O(k log N)` for separate binary searches.

**Four lists, two queries** has 22 values in its lists and 34 in its rows. The query for 40
probes the top row four times, then makes one comparison in each of the three rows below.
**Below everything and above everything** shows the two edges: a query smaller than everything
stops at the left end of every row, and one larger than everything runs off the right end,
where every answer is `none`. **A long bottom list sends copies up** shows the copies piling up
in the short lists above a long one; **Values found in several lists** has 30 in all four lists
and 70 in three.

## Pitfalls

- **Promoting too much or too little.** Promoting every second value keeps the next search to
  one step back. Promoting every third value needs up to two steps, and so on; promoting none
  means a full binary search per list again.
- **Forgetting the step back.** The bridge end is a candidate, not the answer: the value just
  before it may also be at least `x`.
- **Confusing positions in the augmented row with positions in the list.** The answer for a
  list is the first *native* value at or after the found position; each augmented position
  stores where that is.
- **Updates.** Inserting a value can change the promoted copies of every row above. Static
  fractional cascading suits data that is built once and queried many times; dynamic versions
  exist but are more involved.

## In practice

Bernard Chazelle and Leonidas Guibas introduced fractional cascading in 1986. Its main use is in
computational geometry, where one query must be answered in many sorted catalogues: it takes the
`log` factor out of each level of a **range tree** (orthogonal range search in `O(log n + k)`
instead of `O(log² n + k)`), and speeds up point location and segment-intersection queries. The
same layout, a short search in one list that hands its position to the next, is used in search
engines that intersect several sorted posting lists, and in **skip lists**, whose higher levels
are promoted samples of the level below.
