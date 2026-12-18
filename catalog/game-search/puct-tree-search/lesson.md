## The idea

[Monte Carlo tree search](../../game-search/monte-carlo-tree-search/) decides what to look
at next with a rule that treats every untried move alike: each must be tried once before any
is tried twice. With three moves that is fine. With three hundred, most of the search budget
goes on moves a competent player would dismiss at a glance.

**PUCT** adds that glance. Every move comes with a **prior**: a probability, fixed before
the search starts, that says how promising the move looks. The search then walks down the
tree by picking, at each position, the move with the highest

`mean + c × prior × √(visits of the position) / (1 + visits of the move)`

The first term is what the search has found: the average score of the simulations that went
through the move, 0 before there are any. The second is a bonus for moves that are still
owed attention. It is proportional to the prior and shrinks every time the move is visited,
so a high prior buys early visits and nothing more.

One simulation has four steps. **Select**: walk down by the rule to a position whose moves
have not been added yet, or to a finished line. **Expand**: add a child for every move
there, each with its prior.
**Evaluate**: finish the line with random moves and take its score. **Back up**: add one
visit and that score to every position on the path.

The tree on screen is a small puzzle: three moves deep, two choices each time, and a score
between 0 and 1 for each of the eight finished lines. A node's label is its move and prior;
the text beside it is its visits and mean, such as `19x 0.89`. A finished line always scores
the same, so only its visits are shown. During selection the two candidates appear among
the variables as `PUCT of a` and `PUCT of b`. The first 4 simulations are shown in full.

In a real system the priors come from a policy network that has looked at the position, and
the evaluation from a value network. Here the priors are numbers typed into the input, the
evaluation is a random playout, and the puzzle is invented. The search itself is the real
algorithm.

## Why it works

The lines under `a` score 0.70, 0.60, 0.65 and 0.60. Under `b`, the lines `t` and `u` score
0.30 and 0.40, `w` scores 0.50 and `v` scores 0.95. The best line is `b b2 v`, but a random
walk does better through `a`: 0.64 on average against 0.54.

In **good-prior** the prior says 70% for `b`, 80% for `b2` and 80% for `v`. At simulation 2
nothing has been visited, so the rule compares bonuses only: 1.5 × 0.3 × √1 = 0.45 for `a`
against 1.05 for `b`. The search goes straight down the right branch, reaches `v` in the
fourth simulation, and ends with 19 of 24 visits on `b`, 16 of them on `v`.

In **misleading-prior** the prior is wrong at every level: 70% for `a`, 60% for `b1`, 60%
for `w`. The three simulations that do go through `b` all end in `t`, so `b` stands at
`3x 0.30`, and the other 20 visits go to `a`. The search chooses `a`. **uniform-prior**, with
50% everywhere, gets it right in the same 24 simulations, by 12 visits to 11.

**misleading-more-search** runs the misleading prior for 160 simulations. The bonus of `b`
keeps growing with the square root of its parent's visits while its own count stays small, so
it is tried again from time to time. One of those visits reaches `b2` and then `v`. From there
the mean does the work: `b2` climbs to 0.87, `b` to 0.78 against 0.64 for `a`, and `b` ends
with 92 visits to 67. A wrong prior cost simulations. It did not change the answer.

## Cost

A simulation walks at most the depth `d` of the tree, scoring each of up to `b` moves per
level, then plays out and backs up: O(b · d) arithmetic. Memory is one record per expanded
position. In systems that use networks, almost all the time goes on the one network
evaluation per simulation, which is why the number of simulations is the budget that
matters, and why spending them where the prior points is worth so much.

## Pitfalls

- **The prior is given, not learned.** Nothing here shows where a good prior comes from. In
  practice it is trained, and often trained to imitate the visit counts of earlier searches.
- **A confident wrong prior with a small budget gives a confident wrong answer.**
  **misleading-prior** puts 20 of 24 visits on the worse move.
- **A prior of zero is final.** The bonus is multiplied by the prior, so a move given 0 has
  none, and with a mean of 0 before its first visit it loses to any sibling that has scored
  anything. Practical systems mix a little noise into the priors at the root for this reason.
- **Means of random playouts mislead.** `b` looks worse than `a` until the search
  concentrates on its best line. The mean only approaches the true value as visits pile onto
  the best replies.
- **The constant matters.** `c` is 1.5 here. Smaller trusts early means more; larger follows
  the prior for longer.
- **The answer is the most visited move**, not the one with the best mean, which may rest on
  a handful of lucky simulations.

## In practice

This is the search inside the game-playing systems that pair a neural network with tree
search for Go, chess and shogi, where a few hundred simulations guided by a learned prior
do work that unguided search needs far more for. The same loop is used wherever something can propose
candidate steps with probabilities and something can score a partial result: choosing
reactions in chemical synthesis planning, picking tactics in automated theorem proving, and
searching over drafts or tool calls proposed by a language model.
