## The idea

Value iteration needs to know the world: what every move does and what it earns. Q-learning
does not. It is given a place to stand and four moves to try, and finds out the rest by
walking around.

What it learns is a table with one number for every move in every cell: an estimate of the
total discounted reward of making that move there and choosing well afterwards. This is the
table `q` on screen, with a row for each cell (named by row and column) and a column for
each of the moves ↑ → ↓ ←. After a move the agent knows three things: the reward it got,
the cell it arrived in, and its own estimates for that cell. Together they say what the move
turned out to be worth:

`target = reward + γ × (best estimate in the cell arrived in)`

The estimate for the move is then shifted part of the way towards the target. The learning
rate `α` says how far: `estimate ← estimate + α × (target − estimate)`. That is the whole
algorithm. Moves are chosen by a rule called ε-greedy: usually the move with the best
estimate, but with probability `ε` a random one, so that every move keeps being tried.

The world is the one from value iteration: reaching the goal is worth +1, the pit −1, every
step costs a little, and a move into a wall leaves the agent where it is. Everything on
screen is in hundredths, so 86 means 0.86. A blank in the table is a move that has never
been tried, and counts as 0. The grid shows the best estimate of each cell, the highlighted
cell is the agent, and `target` appears among the variables. The first episode, one walk
from the start to an exit, is shown move by move. After that the tables are brought up to
date after episodes 2, 4, 8 and so on, and the chart shows how many steps an episode took
on average since the previous point.

## Why it works

Follow the first episode of **A 3 by 4 world**. Nothing is known, so the first seven moves
all have the target −4: the cost of the step, plus 0.9 times a neighbour that is still
worth 0. With `α = 0.5` each estimate goes half way, to −2. The eighth move enters the goal
and its target is −4 + 0.9 × 100 = 86, so the estimate becomes 43. In the second episode
the same move is made again and goes half of the remaining way, to 65, and the move that
leads to that cell now has something to learn from. The goal's reward creeps backwards
along the path, roughly one cell per episode, and after 64 episodes the cells along the
bottom and up the right-hand side read 43, 52, 62, 73, 86: the values that value iteration
computed for the same world.

Two things make this converge to the right numbers. The first is that the target uses the
best estimate in the next cell, not the estimate of the move the agent actually makes next.
The table therefore describes the result of choosing well from then on, even while the
agent itself makes random moves; this is what "off-policy" means. The second is repetition:
the true values are the only numbers for which every target equals its estimate, and each
update moves one estimate towards its target. If every move in every cell keeps being
tried, and the learning rate is reduced over time when the world involves chance, the table
converges to the true values.

The chart has a hump: episodes 3 and 4 are longer than the first two. A move that has been
tried once has an estimate of −2, while an untried one still counts as 0 and looks better,
so the agent is drawn to whatever it has not done yet. Starting with estimates that are
too high is a way to explore without any randomness.

## Cost

One step costs a comparison of four numbers and one update, whatever the size of the world.
The table needs a number for every move in every state. What cannot be stated simply is how
many steps are needed: a reward has to be found by wandering before anything can be learned
from it, and then it spreads one move per visit. **Stopped after 4 episodes** shows the
state in between. The cells next to the goal have learned something, the estimates around
the start are all slightly negative, and following the best known moves from the start does
not lead to an exit: the best move there is ↓, into the edge of the grid, only because its
estimate is the least negative of four numbers that are all about −4.

## Pitfalls

- **Without exploring, the first way found is kept.** In **No exploring** `ε` is 0. The
  agent finds a way to the goal that takes six steps and repeats it from then on: the chart
  is flat at 6. A way of four steps exists: three cells up from the start and one to the
  left. The row of cell 2,2 shows why it is never found: ↑ was tried early, when the cell above was still worth
  nothing, and holds −6, while ← has grown to 43. A move is only corrected by making it
  again. **Exploring one move in five** is the same world with `ε = 0.2`, and it ends on
  the four-step path.
- **Exploring has a price.** In that last input the chart settles near 5, not 4, because
  one move in five is still random. The table knows the best path; the agent does not walk
  it until `ε` is turned down.
- **The learning rate.** In this world a move always has the same result, so `α = 1` would
  be best. When results vary, the estimate must average over them, and that needs a small
  `α`, at the cost of slower learning.
- **Estimates away from the path are poor.** In **A 3 by 4 world** the top-left cells end
  at 23 and 67 where the true values are 62 and 73. They are rarely visited once a good
  path is known. The table is reliable only where the agent has been often.
- **Ties.** Among equal estimates this implementation takes the first, in the order ↑ → ↓ ←.
  In the first episode that walks the agent up into the top edge, where it has to bump
  once before the estimate for ↑ drops below the others. A different order gives a
  different first episode, and without exploring possibly a different final path.

## In practice

Q-learning with a table works for problems small enough to list every state: small control
tasks, games on small boards, and teaching examples. Its importance is as the base
of larger methods. Replace the table with a neural network that takes the state and returns
an estimate for every move, train it on stored experience, and the result is the deep
Q-network that learned to play Atari games from the screen. SARSA is the close relative
that uses the move actually made next in its target, and so learns the worth of its own
exploring behaviour, which is the safer choice when a random step can be expensive. And
when the rules of the world are known there is no need to learn by trial at all: value
iteration computes the same numbers directly.
