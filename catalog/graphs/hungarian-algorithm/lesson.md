## The idea

Some workers and the same number of jobs; the table says what each worker would charge for
each job. Give every worker exactly one job, every job to exactly one worker, so that the
total charge is as small as possible. This is the **assignment problem**. Trying every
assignment means trying n! of them, 120 for five workers and over three million for ten.
The Hungarian algorithm (Kuhn, 1955, building on work by Kőnig and Egerváry) solves it in
polynomial time.

It rests on one observation. Taking the same amount off every entry of a row changes the
cost of *every* complete assignment by that amount, because every assignment uses exactly
one entry of that row. The same holds for a column. So such changes never change which
assignment is cheapest. The algorithm uses them to make zeros, and looks for a complete
assignment made of zeros only: a set of n zeros with no two in the same row or column. If
one exists it costs nothing in the changed table, nothing can cost less, and so it is the
cheapest assignment in the original table too.

On screen, **costs** is the original table and never changes; **reduced** is the working
copy. First each row's smallest entry is read and taken off the row, then the same for
each column. Then the algorithm finds as many **independent zeros** as it can, zeros with
no two in a row or column, and marks them yellow. If there are n of them, it is done: they
turn green in both tables and `total cost` adds up the original charges.

If there are fewer, it covers every zero with as few straight lines (whole rows or whole
columns) as possible: there are always exactly as many lines as independent zeros. The
covered cells go dark. Among the uncovered cells it finds the smallest value (pink), takes
it off every uncovered cell and adds it to every cell covered by two lines. Cells covered
by one line keep their value. That makes at least one new zero, where the pink cell was,
and the search for independent zeros starts again.

In **Four workers, one adjustment** the reductions leave three independent zeros, covered
by the rows of Ben and Dee and the column for wiring. The smallest uncovered value is 6, in
Cy's row under digging; after the adjustment that cell is a zero, and four independent
zeros give Ana wiring, Ben painting, Cy digging and Dee the pipes, for 69 + 37 + 11 + 23 =
140. In **The reductions alone are enough** the row and column reductions already leave
four independent zeros, and the answer, 13, needs no adjustment at all. **Five workers, two
adjustments** needs two rounds of lines before five independent zeros appear.

## Why it works

Two facts carry the argument.

First, the adjustment is itself a combination of row and column changes, so it preserves
the cheapest assignment. Subtracting m from every row that has no line and adding m to every
column that has a line takes m off the cells covered by nothing, adds m to the cells covered
twice, and leaves the cells covered once alone, which is exactly the step on screen. The
entries also stay non-negative: m is the smallest uncovered value, and covered cells only
grow. A zero-cost assignment in a non-negative table is therefore a cheapest one.

Second, the step makes progress. Say the lines are r rows and c columns, with r + c = L < n.
The uncovered cells number (n − r)(n − c) and the doubly covered ones r · c, so the table's
total falls by m · ((n − r)(n − c) − r · c) = m · n · (n − L), which is positive. With whole
numbers the total cannot fall for ever, so the loop ends.

The lines themselves come from Kőnig's theorem, which says that in a bipartite graph the
largest matching has as many edges as the smallest set of nodes touching every edge. Here
rows and columns are the two sides and each zero is an edge. A maximum matching is the set
of independent zeros. To find the lines, start from every row without a matched zero, go
from a row to every column where it has a zero, and from a column back along its matched
zero to a row. The lines are the rows this does *not* reach and the columns it does reach.
Each line goes through exactly one matched zero, and no zero is left uncovered.

## Cost

The reductions take O(n²). Each round then finds a maximum matching among the zeros, which
the version on screen does from scratch with simple augmenting paths in O(n³), and draws the
lines and adjusts in O(n²). The work therefore depends on the number of rounds. With the
same matching, each adjustment creates a zero that lets the line construction reach one
more column, so at most n adjustments can pass before the matching grows, and it grows at
most n times. The textbook formulation keeps the matching and the row and column amounts
from one round to the next and grows the matching one augmenting path at a time; with that
bookkeeping the whole algorithm runs in O(n³). The version shown is the same method,
written for clarity rather than speed. Space is the n × n table.

## Pitfalls

- **Covering zeros greedily.** Drawing a line through whichever row or column has the most
  zeros does not always give the fewest lines, and with too many lines the algorithm wrongly
  concludes that the zeros already contain an assignment. Use a maximum matching and
  Kőnig's construction, as here.
- **Picking zeros greedily.** The same mistake in the other direction: choosing a zero in
  each row from the top can block a later row. The matching step moves earlier choices when
  it has to.
- **Adding to cells covered once.** Only cells under two lines gain the smallest value.
  Cells under one line are unchanged.
- **Reading the answer from the reduced table.** The positions come from the zeros, but the
  cost must be summed from the original table.
- **Maximising.** For the most profitable assignment, replace every entry x by (largest
  entry − x) and minimise. Rectangular tables are padded with a row or column of zeros.

## In practice

Assignment problems are everywhere: drivers to orders, nurses to shifts, tracking (which
detection in this frame is which object from the last frame), matching the vertices of two
shapes. SciPy's `linear_sum_assignment` solves them, using a shortest-augmenting-path
variant of the same method that also handles rectangular tables. The assignment problem is
also a special case of minimum-cost flow, with every capacity 1, and the Hungarian
algorithm's row and column amounts are exactly the dual variables, or potentials, that
minimum-cost flow algorithms keep. For very large sparse problems, auction algorithms and
general min-cost flow solvers are used instead.
