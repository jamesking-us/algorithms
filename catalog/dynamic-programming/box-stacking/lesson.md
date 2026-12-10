## The idea

There are a few kinds of box, and as many copies of each as wanted. A box can be stood on any
face. The goal is the tallest possible stack in which each box sits on one whose base is
strictly larger in both directions: strictly wider and strictly deeper.

Two steps turn this into something familiar.

1. **Rotations.** A box with sides `x`, `y`, `z` can stand three ways: with height `x` on an
   `y × z` base, height `y` on `x × z`, or height `z` on `x × y`. Turning a base round does not
   change which boxes fit on it, so write every base with its shorter side as the width. Each
   box becomes three rows of the **boxes** table, named `A1`, `A2`, `A3` and so on.
2. **Sorting.** Sort the rows by width, widest first, and by depth among equal widths. Now any
   box that can sit on another comes after it in the table.

The table is shown already sorted. What remains is a longest increasing subsequence, except
that each element is worth its height instead of 1. For each row, from the top, the code reads
its height, width and depth, then compares with every row above it. When the row above is
strictly wider and strictly deeper, its **tallest stack** value plus this row's height is a
candidate. The best candidate, or the row's own height if nothing fits under it, goes into the
last column.

The largest value in that column is the answer, the `tallest` variable. Following the links
back marks its rows, and the **stack** plane draws them from the side, each box as wide as its
base, bottom box first. In **Four boxes** the stack is 60 high and uses seven boxes: two each
of boxes B, C and D, and one of box A.

## Why it works

Let `best[i]` be the tallest stack with rotation `i` on top. The box under it, if any, is some
rotation `j` with a strictly larger base, and the stack beneath `j` is the tallest stack ending
in `j`; otherwise the stack could be made taller. So
`best[i] = height[i] + max(best[j])` over the rows `j` with a strictly larger base, or just
`height[i]` if there is none. Sorting puts every such `j` above `i`, so its value is ready.

The strict inequality is also why boxes may be reused without any bookkeeping: a rotation can
never sit on itself, so no stack uses the same rotation twice, and two rotations of the same box
are just two different rows.

## Cost

With `b` kinds of box there are `n = 3b` rows. Sorting is `O(n log n)`, and the table compares
every pair of rows once: **O(n²)** time and **O(n)** extra space.

## Pitfalls

- **Forgetting rotations.** With each box standing only as given, **Four boxes** reaches only 19.
- **Not normalising the base.** If the width is not always the shorter side, a base written
  `6 × 4` will not be recognised as fitting on `5 × 7`.
- **Comparing areas.** A larger area does not mean a box fits: `1 × 10` has a smaller area than
  `4 × 4` but cannot sit on it. Both sides must be compared. Areas are fine for sorting, though.
- **Equal bases.** **Three cubes** gives each cube three identical rows, and the rows of one cube
  cannot sit on one another, because the base must be strictly smaller. The answer is one of
  each cube, 6 high.

## In practice

Box stacking is the classic exercise in reducing a problem to longest increasing subsequence.
The same reduction handles nesting envelopes (the "Russian doll" problem), scheduling jobs that
must fit inside one another, and chains in any partial order with two coordinates. When the
weights are all 1 and the comparison is two-dimensional, sorting by one coordinate (with ties
in the other coordinate in reverse) leaves a pure LIS that can be solved in `O(n log n)`.
