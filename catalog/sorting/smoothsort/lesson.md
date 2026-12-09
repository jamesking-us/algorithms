## The idea

Heapsort builds one max-heap and then takes its largest value off again and again. It does
the same amount of work whatever the input, even when the input is already sorted.
Smoothsort, by Edsger Dijkstra (1981), keeps the two phases of heapsort but replaces the one
heap by a **row of heaps** that fits an input in order so well that almost nothing moves.

The heaps have special sizes, the **Leonardo numbers** 1, 1, 3, 5, 9, 15, 25, 41, … where
each is the sum of the two before it plus one. A Leonardo heap of order `k` holds `L(k)`
values: a root, stored at its **right** end, over a heap of order `k-1` on the left and a heap
of order `k-2` just before the root. Each bracket under the array is one heap, labelled by
its order: `L3` spans 5 values, `L2` spans 3, and `L1` and `L0` one each. The roots, at the
right ends of the brackets, increase from left to right, so the largest value of all is the
root of the last heap.

**Grow.** Each new value either becomes the root over the last two heaps, when their orders
are consecutive, or starts a new heap of one. Watch two brackets merge into a longer one with
the new value as its root. The new root then moves left along the roots while the root
before it is larger, and finally sinks into its heap as in heapsort.

**Shrink.** The largest value left is at the end: it turns green and stays. If it was the
root of a heap of order `k ≥ 2`, its two subheaps become heaps of their own: one bracket
splits into two. Their roots are put back in order with the same steps as before.

## Why it works

Two invariants hold between steps: every heap has no child larger than its parent, and the
roots increase from left to right. Adding a value can break only the second one at the new
root; moving that root left past larger roots and letting it sink repairs both. The same
repair is applied to each exposed root in the shrink phase. So the last value in the row of
heaps is always the largest, which is exactly what the shrink phase takes.

The orders always decrease along the row (except that the last two may be `L1` and `L0`), and
the Leonardo numbers grow like the Fibonacci numbers, so there are only `O(log n)` heaps and
each is `O(log n)` deep.

## Cost

Each step moves a root along `O(log n)` roots and down `O(log n)` levels, so the worst case is
`O(n log n)`, as for heapsort, with no extra memory.

The point is the best case. In **Already sorted** every new root is already the largest, so
nothing moves left or sinks, and taking a root off exposes two subheaps that are in order
too: 37 comparisons and **no swaps** for 12 values, where heapsort makes 55 comparisons and 40
swaps on the same input. For 1000 sorted values it is 5893 comparisons against heapsort's
17583: linear against `n log n`. On **Random, 12 values** (68 comparisons) and **Reversed**
(79) smoothsort does more work than heapsort; the gain is only for input that is already
nearly in order.

## Pitfalls

- **Leonardo heaps are not binary heaps.** Children are found by subtracting sizes from the
  root's position, not by `2i+1`, and the two subtrees have different sizes.
- **Forgetting the order of the roots.** Sinking into one heap is not enough: a heap's root
  must also be no smaller than the root to its left, or the shrink phase takes the wrong value.
- **Comparing only with the root to the left.** A root moves left only if the root before it
  is larger than the root **and** both of its children; otherwise sinking is enough.
- **It is not stable**, and it is intricate. Dijkstra's version tracks the heap orders in a
  bit vector and skips some repairs during growth; this one keeps a list of orders and always
  repairs, which is simpler and has the same costs.

## In practice

Smoothsort is admired more than used: it is hard to get right, the constant factors are
higher than heapsort's, and it is not stable. Adaptive merge sorts such as Timsort get the
same linear time on sorted input, and stability, more simply, at the price of extra memory.
Smoothsort's niche is an adaptive sort with `O(1)` extra memory and an `O(n log n)`
guarantee; some C libraries (musl's `qsort`) use it for that reason.
