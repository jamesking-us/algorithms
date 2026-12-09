## The idea

Binary search needs to know both ends of the range before it starts. Exponential search
finds the right-hand end by itself: it probes positions 1, 2, 4, 8, … and doubles until it
reaches a value that is not less than the target, or runs past the end. The target, if it is
present, lies between the previous probe and this one, and an ordinary binary search of that
stretch finishes the job.

Watch the pointer `bound` leap to the right in growing jumps. When it stops, the bright range
appears from `bound / 2` to `bound`, and `lo`, `mid` and `hi` take over.

## Why it works

Suppose the doubling stops at `bound`.

- The previous probe, if there was one, was at `bound / 2` and held a value less than the
  target. The array is sorted, so everything before it is less than the target too.
- Either `bound` is past the end, or `a[bound]` is not less than the target. In the second
  case everything after `bound` is at least `a[bound]`, so if the target occurs out there it
  also occurs at `bound`.

So if the target is in the array, it is in `bound / 2 .. min(bound, n - 1)`, which is exactly
the statement binary search needs to start from.

## Cost

For a target at position `i`, the doubling stops after about `log₂ i` probes, and the stretch
left for binary search is no longer than `i`, which costs about `log₂ i` more. The total is
about `2 log₂ i`, and the length of the array does not appear in it.

| Target | Probes |
|---|---|
| At position `i` | about `2 log₂ i` |
| Near the end, or absent | about `2 log₂ n` |

Plain binary search takes about `log₂ n` wherever the target is. Exponential search wins when
the target is near the front (roughly, before position `√n`) and loses by up to a factor of
two otherwise. On 20 bars you will not see a saving; the point is what the cost depends on.

## Pitfalls

- **Running off the end.** Test `bound < n` before reading `a[bound]`, and clamp the upper end
  of the binary search to `n - 1`. Choose **Target near the end**: `bound` jumps from 16 to 32
  in an array of 20.
- **Starting at 0.** Doubling zero gives zero. Start `bound` at 1; the range `bound / 2 ..
  bound` then still covers position 0.
- **Overflow.** In a very large array, doubling a fixed-width `bound` can overflow before it
  passes `n`.

## In practice

It suits sorted data whose length is unknown or effectively unbounded, where there is no `hi`
to give to binary search. It is also called galloping search. Timsort, the sorting algorithm
of Python and of Java's object sorts, gallops while merging: when one run keeps winning, it
uses exponential search to find how many of its elements can be moved at once. Intersecting
a short sorted list with a very long one uses the same trick.
