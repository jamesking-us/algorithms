## The idea

If the values are spread evenly between the smallest and the largest, a value's size tells you
roughly where it belongs: a value a third of the way from the minimum to the maximum belongs
about a third of the way along the sorted array. Flashsort turns that guess into an algorithm.
It divides the range from the minimum to the maximum into `m` equal **classes**, moves every
value into the block of the array reserved for its class, and lets insertion sort tidy up
inside the blocks.

The captions announce five phases:

1. **Minimum and maximum.** One pass, with pointers `min` and `max`.
2. **Classify and count.** The class of `v` is `(m − 1) · (v − min) / (max − min)`, rounded
   down, so the minimum is in class 0 and the maximum in class `m − 1`. Row `count` of the
   table `classes` counts the values in each class.
3. **Prefix sums.** Row `end` becomes the running total of the counts: class `k`'s block ends
   just before position `end[k]`.
4. **Permute in cycles.** Pick up a value (shown as `carrying`), drop it at the top of its
   class's block, which is one below `end[k]`, decrease `end[k]`, and pick up the value that
   was there. Carry on until the cycle comes back to the position it started from (pointer
   `cycle`). Each `end[k]` walks down as its block fills, and ends at the start of the block.
5. **Insertion sort** over the whole array, which is now nearly sorted.

## Why it works

After phase 3, the blocks partition the array: class `k` owns positions `end[k−1] .. end[k]−1`.
During phase 4, positions from `end[k]` to the end of class `k`'s block hold values of class
`k` that have been placed; everything else is still to be moved. A cycle always drops a value
into an unfilled slot of its own block, so each value is moved once, and a position that is
already filled is recognised by being at or past `end` of its value's class and skipped.
Swapping the maximum to the front first makes the very first cycle start correctly. When
phase 4 ends, every value is in its class's block and the classes are in order, so no value
is more than one block away from its final place. Insertion sort finishes the job, and the
classes never need sorting one by one.

## Cost

Phases 1 to 4 take `O(n + m)` time and need only the `m` counters, no second array: the
permutation is done in place. With `m` about `0.43 n` (Neubert's recommendation) and evenly
spread values, each class holds a couple of values and the insertion sort is linear, so the
whole sort is `O(n)`. **Evenly spread, 16 values, 7 classes** needs only 9 swaps in the
final pass.

The insertion sort is also the weak point. If most values fall into one class, the final pass
does all the work, `O(n²)`. **One outlier: nearly everything in class 0** has thirteen values
between 2 and 14 and one of 95; the outlier stretches the range so far that only it leaves
class 0, and the insertion sort makes 37 swaps.

## Pitfalls

- **Skewed data.** The class formula assumes an even spread. Clusters or a single extreme
  value put everything in a few classes. Robust versions sort large classes recursively
  instead of finishing with insertion sort.
- **All values equal.** `max − min` is 0 and the formula divides by it. Check first: the
  array is already sorted.
- **Overflow.** `(m − 1) · (v − min)` can overflow a 32-bit integer for large values. The
  classic code uses a floating-point factor `(m − 1) / (max − min)` instead, which brings its
  own rounding questions; here the integer product is small enough.
- **Stopping the permutation.** The cycle loop needs a correct end test: it stops after `n − 1`
  values have moved, or when the position it starts from is already filled.
- **Expecting stability.** Cycles move values past equal ones; the sort is not stable.

## In practice

Karl-Dietrich Neubert published flashsort in Dr. Dobb's Journal in 1998. It belongs to the
family of **distribution sorts** with bucket sort and counting sort, and stands out for doing
the distribution in place, with `m` counters instead of `n` extra slots. It is fast on
uniformly distributed numeric keys, such as measurements or simulation output, and slow on
skewed ones, which is why general-purpose libraries prefer comparison sorts. The same idea, a
guess of each key's position from its value, reappears in **interpolation search** and in
learned index structures, which replace the straight line with a fitted model of the key
distribution.
