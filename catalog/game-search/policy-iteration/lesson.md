## The idea

A policy is a plan that says what to do in every state: here, an arrow out of every cell of a
grid. Policy iteration finds the best plan by alternating two steps until the plan stops
changing.

1. **Evaluate.** Work out what the current policy is worth from every cell: the total
   discounted reward collected by following the arrows from there. For a fixed policy this
   is a set of linear equations, one per cell:
   `V(s) = step reward + γ × V(where the arrow from s leads)`.
2. **Improve.** In every cell, look at all the neighbours and point the arrow at the one
   that gives the largest `step reward + γ × V(neighbour)`, if it is strictly better than
   where the arrow points now.

The world on screen is the one from value iteration, with moves that always succeed. The
goal is worth +1 and the pit −1, and either ends the game. Every other move earns the step
reward of −0.04, and future rewards are discounted by `γ = 0.9`. Each open cell is a node,
labelled by row and column, with an edge to each open neighbour. The edges of the current
policy are highlighted, so every cell shows one arrow. The number beside a cell is its value
under the current policy.

The first sweep of the first evaluation is shown cell by cell: the highlighted cell takes the
value of the cell its arrow leads to, times 0.9, minus 0.04. The later sweeps run unrecorded
until no value moves by more than the tolerance of 0.001; then the values that changed are
brought up to date and a note says how many sweeps were needed. During improvement each cell
in turn inspects its neighbours, and an arrow that changes moves visibly. The variable `round`
counts the rounds. At the end the path from the start along the arrows is marked.

## Why it works

The improvement step is justified by the policy improvement theorem: if in some state you
switch to a move that is better according to the current policy's own values, and follow the
old policy everywhere else, you do at least as well from every state, and strictly better
from that one. Every round therefore produces a policy at least as good as the last, and
since a round only ends without change when no single switch helps, the final policy is
optimal: its values satisfy the Bellman optimality equation that value iteration solves.

**A 3 by 4 world, starting with every arrow pointing left** starts from a poor plan. Cells
on the left edge cannot move left, so they take the next move clockwise, which is up, and the
top-left cell, which can move neither left nor up, points right. The top row's first two
cells now point at each other, and every other arrow leads, sooner or later, into that loop. A loop never ends,
so its cells are worth −0.04 per step forever, which with `γ = 0.9` comes to −0.4; that
takes 23 sweeps to settle. Improvement then turns one arrow, the one beside the goal, and
the next rounds spread the effect backwards: 2 arrows change, then 1, then none, after four
rounds. From the start the policy reaches the goal in 5 steps.

**The same world, starting with every arrow pointing up** needs only two rounds: most of the
upward arrows are already part of a good plan, and the first evaluation settles in 4 sweeps.
**A pit on the short way** puts the pit on the bottom row between the start and the goal.
The first policy walks right, straight into it. One improvement turns three arrows, and the
second round confirms the plan: up the left side, along the top row and down to the goal,
9 steps instead of the 5 that the pit blocks.

## Cost

An improvement step looks at every move in every state: `O(|S| × |A|)`. Evaluation is the
expensive part. Solved exactly as a linear system it costs `O(|S|^3)`; done by sweeps, as
here, each sweep costs `O(|S|)` for a deterministic policy, and the number of sweeps grows
with `1 / (1 − γ)`. The number of rounds is the remarkable part: in practice it is small and
grows slowly with the size of the problem. Here it is 4, 2 and 2. Value iteration, by
contrast, does one cheap update per state per sweep but may need many more sweeps, because
it never commits to a plan.

## Pitfalls

- **Change an arrow only for a strict improvement.** If two moves are equally good and the
  rule is "take the best, first in order", the algorithm can switch between them forever and
  never detect that nothing has improved. Here an arrow moves only when the new move is
  strictly better.
- **Policies with loops.** A policy that goes round in a circle is a legitimate policy, and
  with `γ < 1` its value is finite: −0.4 per cell in the first input. With `γ = 1` the loop's
  value would be −∞ and the sweeps would never settle; that is why there is a limit on
  sweeps as well as a tolerance.
- **Evaluation does not need to be exact.** Improvement only needs the values good enough to
  rank the moves. Stopping evaluation after a few sweeps gives modified policy iteration,
  which is often faster in total. Stopping after one sweep gives value iteration.
- **The step reward shapes the answer.** With −0.04 per step, the long way round in **A pit
  on the short way** is worth more than the pit. If steps cost enough, the pit becomes the
  better exit; if steps earned a reward, the best policy would avoid both exits and circle
  forever.

## In practice

Policy iteration is the textbook method for Markov decision processes small enough to list
every state: inventory and maintenance problems, queueing control, small games. Its
convergence in very few rounds makes it attractive when evaluation can be done exactly with a
linear solver. Its structure, evaluate the current behaviour and then improve it, is
the pattern behind most of reinforcement learning: actor-critic methods learn a value
estimate (the critic) and use it to improve a policy (the actor), and SARSA can be read as
policy iteration done one sample at a time.
