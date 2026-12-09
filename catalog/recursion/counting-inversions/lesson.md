## The idea

An inversion is a pair of positions `i < j` where `a[i] > a[j]`: two values in the wrong order.
The count measures how far an array is from sorted. **Already sorted: no inversions** has
none, and **Reversed: every pair is an inversion** has all `8 · 7 / 2 = 28`.

Checking every pair takes `n²/2` comparisons. Merge sort can count them on the way instead.
Split the array in half, sort and count each half recursively, then merge the two sorted
halves. Inversions inside each half were counted by the recursive calls. What remains are
pairs with one value in each half, and the merge finds those all at once.

In the trace, the top array is being sorted. The `aux` array below holds a copy of the part
being merged, with the `left run` and `right run` bars over the two sorted halves. Whenever
the merge takes a value from the right run while values remain in the left run, the
`greater and before it` bar covers those remaining left values. Each of them is larger than
the value just taken and stood before it, so each is one inversion, and `inversions` grows by
the length of the bar.

## Why it works

Each inversion `(i, j)` is counted at exactly one merge: the one where `i` and `j` are first
in different halves. Before that merge, they were inside the same subarray and the pair was
left to a deeper call. After it, they are in the same sorted run and the pair is gone.

Sorting a half does not change which pairs cross between the halves. Every value of the left
run still stood before every value of the right run in the original array. So during the
merge, a crossing pair is an inversion exactly when the left value is larger.

When the merge takes `aux[j]` from the right run, every left value already taken was not
larger than it, or it would not have gone first. Every left value still waiting, from `i` to
`mid`, is larger, because the left run is sorted and `aux[i]` already lost the comparison. So
`mid − i + 1` is the number of crossing inversions with `aux[j]`, and adding it for every
right value counts all of them.

## Cost

The counting adds one subtraction to each step of the merge, so the cost is merge sort's:
`O(n log n)` time and `O(n)` extra space. **Ten values** has 45 pairs and 25 inversions, but
the merges make only 24 comparisons. On large inputs the gap matters: a million values have
about 5 × 10¹¹ pairs, against about 2 × 10⁷ merge steps.

The count itself can reach `n(n − 1)/2`, which for `n = 100,000` is about 5 × 10⁹ and does
not fit in a 32-bit integer.

## Pitfalls

- **Counting ties.** Equal values are not an inversion. The merge must take from the left run
  when the two values are equal; taking from the right would count each tie. **Repeated
  values are not inversions** has 13 inversions, not more.
- **Adding 1 instead of `mid − i + 1`.** Only one inversion per right value is counted, and
  the result is wrong whenever two or more left values are waiting.
- **Counting when the left run is empty.** Once `i > mid` no left values remain, and right
  values taken after that add nothing.
- **Sorting in place without wanting to.** The algorithm sorts the array as it counts. Work
  on a copy if the original order is still needed.
- **32-bit counters** overflow, as above.

## In practice

The inversion count between two rankings of the same items is the Kendall tau distance, used
to compare search result orders, recommendation lists and survey rankings. It is the number
of swaps insertion sort or bubble sort would make, so it measures how "nearly sorted" an
input is for adaptive sorts. Its parity is the parity of a permutation, which decides, for
example, whether a 15-puzzle position can be solved. A Fenwick tree over the value range
counts inversions in `O(n log n)` too, and is the usual choice when the values are small
integers. See [merge sort](../../sorting/merge-sort/) for the sort on its own.
