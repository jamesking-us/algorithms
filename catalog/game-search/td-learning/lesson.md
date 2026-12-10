## The idea

**Temporal-difference learning** estimates how good each state is from experience, without a
model of the environment. It sits between two older ideas: like Monte Carlo methods it learns
from sampled episodes, and like dynamic programming it **bootstraps**, updating an estimate from
other estimates instead of waiting for the final outcome.

The topic uses Sutton's **random walk**, shown as the `chain` graph. A walker starts in the
middle state and steps left or right with equal chance until it falls off an end. Falling off the
right end (`1`) pays 1, falling off the left end (`0`) pays 0, and nothing else pays anything.
The value of a state is the expected payment from it, which here is the chance of leaving on the
right; with n states, state s has true value s / (n + 1). The `true` column of the `values`
table lists these.

Every estimate starts at 0.5. After each step from state s to state s′ with reward r, **TD(0)**
moves the estimate of s towards the **TD target** r + V(s′):

    V(s) ← V(s) + α · (r + V(s′) − V(s))

The bracket is the **TD error**, shown in its own variable; α, the **learning rate**, sets how
far the estimate moves. The node the walker is on is marked **Walker**, each node shows the current
estimate of the first learning rate, and the `values` table shows the estimates for every rate.
All rates learn from the very same walks, so their columns can be compared directly.

The first episodes are recorded step by step; after that the trace skips ahead and shows only
what changed every few episodes, with the `episode` variable saying how far it has got. The
`error` chart plots the mean distance between the estimates and the true values.

## Why it works

The true values satisfy the **Bellman equation**: V(s) is the average, over the next step, of
r + V(s′). The TD target is a one-sample version of that average, so the update nudges V(s)
towards what the equation says it should be, given the current estimate of the next state. As
estimates near the ends become right, the right values flow backwards along the chain one step
at a time. With a learning rate that shrinks suitably over time, TD(0) provably converges to
the true values; with a small constant rate, as here, the estimates settle into a band around
them whose width grows with α.

- **classic**: five states A to E, α = 0.1. In the first episode only E changes, because with
  every estimate at 0.5 and no reward on the way, the TD error is 0 everywhere except at the step
  off an end; the caption points this out. After 100 episodes the estimates are 0.14, 0.29, 0.49,
  0.69 and 0.83, close to 1/6, 2/6, … 5/6, and the error has fallen from 0.19 to about 0.02.
- **two-rates**: the same chain at α = 0.05 and α = 0.5, learning from the same walks. The
  error chart shows the large rate ahead after the first episode and then jumping between about
  0.09 and 0.22, since every walk drags its estimates a long way: at the end its estimates for
  A, B and C are near 0 after a run of walks to the left. The small rate falls slowly but
  steadily, to about 0.03 by episode 60, and ends well ahead, 0.07 against 0.19.
- **rate-one**: α = 1 replaces each estimate by its latest target, so an estimate simply copies
  the estimate of the state the walker went to next. The values snap to 0 or 1 according to
  recent walks and the error stays stuck around 0.3: nothing is averaged, so nothing settles.
- **long-chain**: nine states. Information has further to travel, so the first episode changes
  only A (the walk left by the left end) and the early estimates stay near 0.5 for a while.
  After 150 episodes they line up near 0.1, 0.2, … 0.9.

## Cost

Each step is O(1) work per learning rate, and memory is one number per state per rate. The cost
that matters is the number of steps of experience needed. A random walk from the middle of n
states lasts about (n + 1)² / 4 steps, and values must spread along the chain from the ends, so
longer chains need more episodes. Each update uses only the next state, which keeps the variance
of the target low compared with waiting for the final outcome (Monte Carlo), at the price of
bias while the next state's estimate is still wrong.

## Pitfalls

- **The learning rate is a trade-off.** Large α learns fast but never settles, small α settles
  close to the truth but slowly, as **two-rates** shows side by side. Decaying α over time gets
  both.
- **α = 1 is not "learn as fast as possible".** It throws away all averaging (**rate-one**).
- **Terminal states are worth 0.** The value after the episode ends must be 0, not an estimate
  that gets updated; here the two end nodes stay at 0 and the reward is carried by the step into
  them.
- **Initial values matter early.** Starting at 0.5 happens to be the average; starting at 0 would
  make the first episodes look quite different.
- **Prediction, not control.** TD(0) evaluates a fixed behaviour. To improve the behaviour, the
  same update is applied to action values, giving SARSA and Q-learning.

## In practice

TD learning is at the heart of reinforcement learning. Tesauro's TD-Gammon (1992) learned to play
backgammon at expert level by TD learning on games against itself, using a neural network in
place of the table. Q-learning, actor-critic methods and the value networks of modern game-playing
and robotics systems all train on TD targets, usually with n-step or TD(λ) targets that look
further ahead than one step, and with replay buffers and target networks to keep bootstrapping
stable when the estimates come from a function approximator.
