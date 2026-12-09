## The idea

If the values are spread evenly over a known range, the size of a value already says
roughly where it belongs in the sorted order. Bucket sort uses that. It cuts the range into
`k` equal parts and gives each part a bucket.

1. **Scatter.** Each value goes into the bucket that covers its part of the range. For
   values from 0 to `limit - 1` that is bucket `v * k / limit`, rounded down. The Variables
   panel shows the sum each time: with eight buckets over 0 to 99, `floor(41 * 8 / 100) = 3`.
2. **Sort each bucket.** A bucket holds only a few values, so a simple insertion sort will
   do.
3. **Gather.** Read the buckets back in order.

On screen the array `a` is above and the row of buckets below, each bucket's values hanging
under it in the order they arrived. Steps 2 and 3 are done together here: each bucket is
emptied into the stretch of the array where its values belong, shown by the bracket
`bucket`, and that stretch is then sorted by insertion. A stretch that has been sorted is
final and turns green.

## Why it works

The bucket of a value never decreases as the value grows. So everything in bucket 2 is
smaller than everything in bucket 3: the buckets are already in order among themselves, and
only the inside of each one is left to sort.

That also fixes where each bucket goes. Its values belong directly after those of all the
buckets before it, which is the position the code keeps in `start`.

The sort is **stable**. Scattering appends, so equal values enter a bucket in their original
order, and the insertion sort moves a value only past strictly larger ones.

## Cost

With `n` values and `k` buckets, scattering is `O(n)` and visiting the buckets is `O(k)`.
What is left is the sorting inside the buckets, and that depends entirely on how the values
are spread.

- **Evenly spread values: no bucket holds more than three.** Sixteen values fall into eight
  buckets, two to a bucket on average. All the sorting takes 9 comparisons and 3 swaps.
  When the values really are uniform and `k` grows with `n`, the expected total is
  `O(n + k)`.
- **Clustered values: everything lands in one bucket.** The ten values lie between 63 and
  74, and all of them fall into bucket 5. Seven buckets do nothing and the algorithm is an
  insertion sort with extra copying: 28 comparisons and 21 swaps. In general that is
  `O(n²)`.
- **Few values: most buckets stay empty.** Five values and eight buckets. Each empty bucket
  still has to be looked at, which is the `k` in `O(n + k)`. Notice 12 and 13: neighbours in
  value, but on either side of the boundary at 12.5, so they land in different buckets.

The buckets need `O(n + k)` memory beyond the array.

Like counting sort and radix sort, bucket sort is not bound by the `n log n` limit, because
it does arithmetic on the values and does not only compare them.

## Pitfalls

- **Assuming an even spread.** Real data bunches up: prices, names, timestamps. If the
  distribution is not known, either choose the bucket boundaries from a sample of the data,
  or sort the large buckets with an `O(n log n)` sort, which caps the damage.
- **An index one past the end.** A value equal to `limit` computes bucket `k`, which does
  not exist. With a range from `min` to `max`, use `(v - min) * k / (max - min + 1)`.
- **Overflow.** `v * k` can exceed the integer type well before `v` does. With floating
  point, rounding at the top of the range can produce `k` in the same way.
- **A bucket function that does not preserve order.** A hash function also scatters values
  evenly, but the buckets then mean nothing in sorted order. That is a hash table, not a
  sort.
- **Too many or too few buckets.** Too few, and the buckets are long and the insertion sort
  dominates. Too many, and time and memory go on empty buckets.

## In practice

Bucket sort is the general member of a family. Counting sort is bucket sort with one bucket
for each possible value, so that nothing inside a bucket needs sorting. Radix sort scatters
by one digit at a time.

On its own it is used where the distribution is known in advance: hash values, random
numbers, measurements with a known range. Its larger role is in parallel and external
sorting. To sort more data than one machine can hold, the key range is cut at boundaries
chosen from a sample, each machine receives one bucket and sorts it, and the results are
already in order from one machine to the next.

General-purpose library sorts do not use it, because they can assume nothing about the
values they are given.
