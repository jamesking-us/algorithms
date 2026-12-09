## The idea

An agent walks on a grid. Two cells end the walk: the goal pays +1 and the pit pays −1.
Every step earns a small reward of its own, usually a negative one, a cost. A reward
collected later counts for less: each step of delay multiplies it by the discount `γ`, a
number between 0 and 1. The question is not "where is the goal" but "how good is it to be
here": the **value** of a cell is the best total of discounted rewards that can be collected
starting from it.

Values obey one local rule. From a cell, the best thing to do is the move whose step reward
plus discounted value of the cell it leads to is largest:

`value(cell) = max over moves of ( step reward + γ × value(next cell) )`

This is the Bellman equation. **Value iteration** turns it into an assignment. Start with
every value at zero, except the goal and the pit, which keep +1 and −1 throughout. Then
sweep over the cells and replace each value by the right-hand side. Repeat until the largest
change made by a whole sweep falls below a tolerance. Once the values have settled, the best
move from any cell is simply towards the most valuable neighbour.

On screen the cells show values in hundredths, because a cell holds a whole number: 86
means 0.86, the goal shows 100 and the pit −100. The first sweep is shown cell by cell: a
cell is highlighted, each of its neighbours is inspected, and the new value is written.
Later sweeps do exactly the same, so only the cells whose displayed value changed are
shown, along with the sweep counter. The chart plots the largest change each sweep made. At
the end the path that the best moves trace from the start is marked.

In this world a move always goes where it is aimed. That is a simplification: the general
method allows a move to have several outcomes with probabilities, and then the bracket in
the equation becomes an average over the outcomes. Nothing else changes.

## Why it works

Watch **A 3 by 4 world**. In the first sweep the top-left cells are updated while all their
neighbours still hold zero, so they get −4: one step's cost and nothing more. The cell next
to the goal gets 86, which is −0.04 + 0.9 × 1. Because the sweep writes into the table it
reads from, cells visited later in the same sweep already see that 86, and the right-hand
part of the grid receives its final values at once. The left column has to wait: each sweep
carries correct values one cell further against the direction of the sweep, and after three
sweeps nothing is left to correct. The fourth changes nothing, which is how the algorithm
knows it is done.

The general argument is short. Take two different tables of values and apply one update to
both. A cell's new value depends on its neighbours' values only through `γ ×` them, and
taking a maximum cannot pull two numbers further apart, so the largest difference between
the two tables shrinks by at least the factor `γ`. Let one of the tables be the true values,
which the update leaves unchanged: every sweep then brings the other table closer to the
truth by that factor. With `γ < 1` the error dies away geometrically from any starting
point. **Discount 0.5** shows the rate exactly: the chart reads 0.5, 0.25, 0.125 and so on,
and the values halve with every step away from the goal (50, 25, 13, 6, 3, 2, 1) until the
start, eight steps away, rounds to 0.

**A pit on the short way** has no discount at all. It still settles, because every step
costs 0.04 and the walk must end: the values are 1 minus 0.04 per step of the shortest safe
way to the goal. The goal is five steps from the start along the bottom row, but the pit
lies on that row, so the start is worth 64 and the path takes nine steps round the wall.
The cell between the start and the pit shows 60: its only safe move is back to the start.

## Cost

One sweep looks at every cell and every move from it: `S × A` steps for `S` states and `A`
actions, and with uncertain moves a further factor for the outcomes of each. The table of
values takes `S` numbers. The number of sweeps `k` depends on the problem. With a discount,
reaching a precision of `ε` takes about `log(1/ε) / log(1/γ)` sweeps, which grows quickly
as `γ` approaches 1: about 45 sweeps per decimal digit at `γ = 0.95`. In worlds like these,
where moves are certain, the count is closer to the length of the longest best path, and
the order of the sweep matters: values flow quickly in the direction of the sweep and one
cell per sweep against it.

The real cost is `S` itself. A grid of 12 cells is a toy. A state described by twenty
yes-or-no facts has a million states, and a table with one entry per state stops being
possible long before a problem becomes interesting.

## Pitfalls

- **No discount and no way out.** In **A sealed room and no discount** the cells behind the
  wall can reach neither exit, steps cost 0.04 and `γ` is 1. Their true value is minus infinity, so the
  numbers sink with every sweep, the chart stays flat instead of falling to zero, and the
  run ends at the limit on sweeps. The cells in the left room are correct all the same. A
  discount below 1 would let the sealed cells settle, at the value of paying the step cost
  for ever.
- **A small change is not a small error.** A sweep that changes nothing by more than `ε`
  can still be `ε × γ / (1 − γ)` away from the true values. At `γ = 0.99` that is a hundred
  times the tolerance.
- **The exits are not updated.** The goal and the pit keep their values. Sweeping over them
  like any other cell would let the goal's value leak away to that of its neighbours.
- **In place or from a copy.** This implementation writes each new value straight into the
  table. Computing every sweep from a copy of the previous table also converges, to the same
  values, but through different intermediate numbers and usually in more sweeps. Two
  programs that should agree step for step must agree on this.
- **Rounded numbers hide differences.** The start of **Discount 0.5** shows 0 although its
  value is positive, and in a larger world many cells would show the same number while
  holding different values. The best move is decided by the values, not by what is
  displayed. Where values really are equal, as they would be with free steps and no
  discount, nothing tells the policy which way to go and it may walk in circles.

## In practice

Value iteration is planning, not learning: it needs the full model, meaning every state,
what each action does there, and every reward. Where that model is known and the state
space is small, it is a standard tool, for inventory and maintenance policies, for motion
planning on grids, and as the inner step of larger methods. With certain moves, no discount
and a cost per step it is the Bellman-Ford shortest-path algorithm under another name.
Practical variants update the states whose neighbours changed most first, instead of
sweeping blindly, or alternate between fixing a policy and evaluating it. When the model is
not known, methods such as Q-learning estimate the same values from experience; when the
state space is too large for a table, the table is replaced by a function fitted to
samples, which is where reinforcement learning with neural networks begins.
