## The idea

The array is **sorted**, and the task is to find two values that add up to a target. Put
`left` on the smallest value and `right` on the largest, and add them. If the sum is too
small, the only way to make it larger is to move `left` one step right. If it is too large,
move `right` one step left. Stop when the sum is exactly the target, or when the pointers
meet.

Every bar a pointer steps off turns grey: it is ruled out and cannot be part of any pair. The
Variables panel shows the current `sum` next to the `target`.

## Why it works

One statement stays true: **no pair that uses a grey bar adds up to the target.** So if a
pair exists, both of its values are still between `left` and `right`.

Suppose `a[left] + a[right]` is too small. `a[right]` is the largest value still in play, so
`a[left]` plus *any* remaining value is also too small. `a[left]` can never be part of a
pair, and ruling it out keeps the statement true. A sum that is too large rules out
`a[right]` in the same way.

Each step rules out one bar. After at most `n - 1` steps either a pair has been found or one
bar is left, and then no pair exists.

## Cost

At most `n - 1` sums, in one pass, with no extra memory. Trying every pair takes
`n(n-1)/2` sums. For the 14 values here that is 13 against 91.

Choose **No pair exists** to see all 13: both pointers take turns until they meet.

## Pitfalls

- **Unsorted input.** The argument for ruling out a bar depends on the order. Sort first, or
  use a hash set of the values seen so far, which needs no order but costs `O(n)` memory.
- **`left <= right` in the loop.** That would let one value be paired with itself.
- **Overflow.** The sum of two large integers can overflow a fixed-width type.
- **Wanting every pair.** After a match, move both pointers and keep going; runs of equal
  values then need care so that pairs are neither skipped nor reported twice.

## In practice

"Two pointers" is a pattern more than an algorithm: two indices sweep an array, and the order
of the data proves that each step discards nothing useful. The merge step of merge sort,
removing duplicates from a sorted array in place and checking for a palindrome all have this
shape. Finding three values with a given sum is this algorithm inside a loop over the first
value, in `O(n²)`.
