## The idea

Each building is a rectangle standing on the ground, given by its left edge, its right edge
and its height. The skyline is the outline of all of them seen from a distance: the upper
edge of their union. It is described by **key points** `(x, height)`, each saying "from `x`
on, the outline is at this height", until the next key point. The last key point is always
at height 0. For **Five buildings** the answer is (2, 10), (3, 15), (7, 12), (12, 0),
(15, 10), (20, 8), (24, 0).

Divide and conquer splits the list of buildings in half, finds the skyline of each half
recursively, and merges the two skylines. A single building is its own skyline: up at its
left wall, down at its right.

The plane shows the buildings in grey. During a merge, the left half's skyline and the right
half's skyline are drawn in two colours, and a vertical sweep line moves from key point to
key point while the merged outline grows behind it. The variables show the height of each
skyline just right of the sweep line. At the end the finished skyline is drawn over the
buildings.

## Why it works

At any `x`, the merged outline's height is the larger of the two skylines' heights there.
Each skyline is flat between its own key points, so the maximum can only change at an `x`
where one of them has a key point. The merge visits those `x` values in increasing order,
like the merge step of merge sort. At each one it updates the height of the skyline that has
the key point, takes the maximum, and records a key point only if the maximum differs from
the last one recorded.

When both skylines have a key point at the same `x`, both heights must change before the
maximum is taken. Otherwise the merged outline gets two key points at the same `x`, the first
at a height that never actually appears. **Shared walls and equal heights** has buildings
that meet at x = 5 and x = 9, and two of the same width with different heights. When its
first two buildings are merged, their roofs, both at height 6, meet at x = 5 and become one
roof from 1 to 9 with no key point at 5. The final result has only five key points.

## Cost

A skyline of `k` buildings has at most `2k` key points, so a merge is linear in the number of
buildings below it. The recursion halves the list each time, giving `T(n) = 2 T(n/2) + O(n)`,
which is `O(n log n)`. **Eight overlapping buildings** makes 15 calls and ends with 9 key
points. A naive method, raising a height map one building at a time, costs time in proportion
to the total width of the buildings, which can be far more than `n`.

## Pitfalls

- **Duplicate heights.** Recording a key point every time the sweep stops, even when the
  height does not change, gives a correct outline with redundant points, such as a point
  at (5, 6) where the first two roofs of **Shared walls and equal heights** meet.
- **Equal `x` in both skylines.** Advancing only one side gives two key points at the same
  `x`, as above.
- **Forgetting the gaps.** **Buildings with gaps between them** drops to 0 between buildings;
  those drops are key points too, and the merged outline must include them.
- **Heights per side.** The merge must remember the current height of each skyline
  separately. Using only the latest key point seen, from whichever side, gives the wrong
  maximum.

## In practice

The skyline problem is a classic interview and contest question, and the merge is the
pattern behind many "upper envelope" computations: the outline of overlapping intervals with
weights, the maximum of piecewise constant functions, and hidden-surface removal in simple
2D rendering. The other standard solution is a sweep over all building edges with a max-heap
of the heights currently standing, also `O(n log n)`. The divide and conquer version has the
advantage that both halves can be computed in parallel.
