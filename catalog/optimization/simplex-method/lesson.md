## The idea

A **linear program** asks for the largest value of a linear objective, such as 3x + 2y,
subject to linear constraints, such as x + y ≤ 4, with x ≥ 0 and y ≥ 0. The points that
satisfy every constraint form a convex polygon, the **feasible region**, and if the problem
has a best point at all, one of the polygon's **corners** is best. The **simplex method**
walks from corner to corner along the edges, each step to a neighbour with a better objective,
until no neighbour is better.

It works on a table, the **tableau**. Each constraint gets a **slack** variable s_r ≥ 0 that
turns it into an equation: x + y + s1 = 4. Each row of the tableau is one such equation, and
the last row, z, holds the objective as z − 3x − 2y = 0. In every row one variable is
**basic**: it appears only in that row, with coefficient 1, so it equals the row's right-hand
side when the other, non-basic variables are 0. At the start the slacks are basic, x = y = 0,
and the walk is at the corner (0, 0). Then each **pivot**:

1. **Entering variable:** the most negative entry of the z row (Dantzig's rule). Increasing
   that variable increases the objective. If there is none, the corner is optimal.
2. **Ratio test:** each row with a positive entry in that column limits how far the variable
   can grow, to rhs / entry. The row with the smallest ratio is the one that runs out first;
   its basic variable **leaves**. If no row limits it, the objective grows without bound.
3. **Pivot:** divide that row by its entry in the column, and subtract multiples of it from
   every other row to clear the column. The entering variable is now basic in its place.

On screen each constraint is a blue line, named by its inequality in the caption as it is drawn, and the green outline is the
feasible region. The diamond is the current corner, the route behind it shows the corners
visited in orange, and the yellow level line passes through all points with the same objective value
as the corner. In the **tableau** the pivot cell is highlighted while its row is divided and
the column cleared. Variables shows `basis`, the basic variable of each row in order; the
`entering` and `leaving` variables; each `ratio` as the test runs; and `z`, the objective at
the current corner.

## Why it works

Setting the non-basic variables to 0 and reading the basic ones from the right-hand side
always gives a corner, because a corner is where two of the lines x = 0, y = 0 and
"slack = 0" cross. A pivot swaps one of those lines for another, which moves to a
neighbouring corner along the shared edge. The z row says how the objective changes per unit
of each non-basic variable; a negative entry means "increasing this improves things". The
ratio test stops at the first constraint the edge meets, so the walk never leaves the
region. When no entry is negative, no edge from this corner goes uphill, and because the
region is convex and the objective linear, a corner with no uphill edge is the global best.

In **Two pivots to the optimum** (maximise 3x + 2y) x has the larger coefficient and enters
first. The ratios are 4, 9 and 3, so `x ≤ 3` stops it at (3, 0) with z = 9. Then y enters,
`x + y ≤ 4` stops it after 1, and at (3, 1) with z = 11 the z row has no negative entry left.
The level line ends touching the region at that corner.

**The steepest coefficient goes the long way round** maximises 3x + 4y. Dantzig's rule picks
y, the larger coefficient, and the walk goes up to (0, 4), across to (2, 4), and down to
(4, 3): three pivots and z = 24. Starting with x would have reached the same corner in two,
via (7, 0). The rule looks one step ahead, not at the whole route.

**A degenerate pivot: a step that goes nowhere** has the constraint `-x + y <= 0` passing
through (0, 0). y enters, but that row's ratio is 0: y can grow by nothing. The pivot still
happens, swapping y into the basis for s1, but the corner stays at (0, 0) and z stays 0. The
basis changed, and with it which edges look uphill: the next pivot moves to (2, 2), z = 6.

In **Unbounded: nothing stops the walk** the region is a strip between two parallel lines
running off to the upper right. The first pivot reaches (2, 0). Then y enters, and every
entry in its column is negative or zero: moving along the edge never meets a constraint. The
walk stops with the edge drawn off the plane and a note that the objective grows without
bound.

## Cost

| Measure | Cost |
|---|---|
| One pivot | O(m · n): every entry of an m × n tableau may change |
| Pivots, typically | a small multiple of m, the number of constraints |
| Pivots, worst case | exponential: the Klee–Minty cube makes Dantzig's rule visit all 2^n corners |
| Memory | O(m · n) |

m is the number of constraints and n the number of variables, slacks included. In theory
the simplex method is exponential; in practice it is fast, and **smoothed analysis**
(Spielman and Teng, 2001) explains why: a tiny random perturbation of any input makes the
expected number of pivots polynomial.

## Pitfalls

- **Cycling.** Degenerate pivots do not move, so a sequence of them can return to an earlier
  basis and loop forever. Bland's rule (always the lowest-numbered eligible variable) or a
  lexicographic ratio test prevents it; this implementation stops at `max_pivots` instead.
- **Rounding.** The tableau is in floating point, so an entry that should be 0 may come out
  as 1e-17. Entries within 1e-9 of zero are treated as zero here; real solvers use careful
  tolerances and refactorise periodically.
- **A starting corner is needed.** Here every right-hand side is at least 0, so (0, 0) is
  feasible. Otherwise a first phase (or the "big M" method) must find a feasible corner, or
  report that there is none.
- **Ties in the ratio test** mean the next corner is degenerate. The upper row wins here.
- **Unbounded is not infeasible.** An unbounded problem has points but no best one; an
  infeasible problem has no points at all. Both need their own answer.

## In practice

George Dantzig published the simplex method in 1947, and linear programming is still one of
the most used tools in operations research: scheduling, routing, blending, planning and the
relaxations inside integer programming. Production solvers (HiGHS, Gurobi, CPLEX) use the
**revised** simplex method, which keeps a factorisation of the basis instead of the whole
tableau and exploits sparsity, and the **dual simplex**, which is the method of choice when
re-solving after adding a constraint. **Interior-point methods** cross the inside of the
region instead of walking its edges and run in polynomial time; solvers often run both and
take whichever finishes first.
