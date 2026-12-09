## The idea

SARSA learns, by trial, how good every move is in every cell, exactly like Q-learning: it
keeps a table with one estimate per move per cell, chooses moves ε-greedily (usually the best
estimate, with probability `ε` a random move), and after every move shifts one estimate part
of the way towards a target. The only difference is the target. Q-learning uses the *best*
estimate in the cell it arrived in. SARSA first chooses its next move, with the same
ε-greedy rule it really plays by, and uses the estimate of *that* move:

`target = reward + γ × Q(next cell, next move)`
`Q(cell, move) ← Q(cell, move) + α × (target − Q(cell, move))`

The update uses state, action, reward, state, action, which gives the method its name.

The world is the cliff walk. The agent starts in the bottom-left corner and the goal is the
bottom-right corner; the cells between them on the bottom row are a cliff, shown with −100.
Every move costs 1, a move into the edge of the grid leaves the agent where it is, and a
step onto the cliff costs 100 and sends the agent back to the start. The grid shows the best
estimate of each cell and highlights the agent. The table `q` has a row for every cell in
which there is a choice to make, named by row and column, and a column for each move
↑ → ↓ ←; the entry being updated is highlighted. The first 12 moves of the first episode are
shown one by one. After that the tables are brought up to date after episodes 1, 8 and 64 and
at the end, and the chart shows the reward per episode, averaged over each ten episodes.

## Why it works

At the start every estimate is 0 and every step costs 1, so each move the agent makes drops
to −0.2 (`α = 0.2`) and the moves it has not tried look better. That alone drives the first
episodes to explore. Rewards and penalties then spread backwards through the table, one move
per visit, as in Q-learning.

What SARSA learns is the value of the policy it actually follows, exploration included. In
**200 episodes, exploring one move in ten**, a cell next to the cliff is dangerous: one move
in ten is random, and a random move there falls a quarter of the time. SARSA's estimates for
the middle-row cells above the cliff include those falls, so the agent learns to keep its
distance.
At the end the best known moves go up to the top row, along it and down to the goal: 10
steps, rather than the 8 of the shortest path, which runs along the middle row right beside
the cliff. Q-learning on the same world, seed and settings learns the 8-step path along the
cliff, because its target assumes the next move will be the best one; but the agent
following it still explores, falls more often, and averages about −23 per episode over the
last 50 episodes against SARSA's −13. Q-learning learns the best path for an agent that will
stop exploring; SARSA learns the best behaviour for the agent as it is.

## Cost

Each step costs one ε-greedy choice and one update, a constant amount of work, and the table
needs one number per move per cell. As with Q-learning, the number of episodes needed is the
real cost. The chart in **200 episodes, exploring one move in ten** starts at −185 per
episode, as the agent wanders and falls, passes −26 by episode 40 and then hovers between
about −11 and −23: the floor is set by the 10-step path, and the bumps are the episodes
where a random move found the cliff. **Stopped after 20 episodes** has learned enough near
the goal but not near the start, and following its best estimates from the start goes round
in a circle.

## Pitfalls

- **The learned values depend on ε.** SARSA's estimates are for the ε-greedy policy. Turn
  exploration down and the values, and the best path, change; the safe detour is only
  better because random moves happen. For an optimal greedy policy in the end, `ε` has to
  be reduced towards 0 during learning.
- **No exploring.** In **No exploring** `ε = 0` and the targets use only greedy moves, so
  SARSA and Q-learning coincide. Estimates that start at 0 still push the agent to try
  everything once, and it finds the 8-step path along the edge of the cliff; with no random
  moves there is nothing to fear. The chart settles at exactly −8.
- **The order of updates matters.** The next move must be chosen before the update and
  then actually be played. Choosing it again after the update gives a different, and
  inconsistent, algorithm.
- **The terminal cell.** At the goal there is no next move, and the target is the reward
  alone. Using the table's entries for the goal cell, which are never updated, happens to
  give the same result when they are 0, and a wrong one otherwise.
- **Ties.** The best move is the first of the equal ones, in the order ↑ → ↓ ←. That is why
  the first episode walks straight up from the start and bumps into the top edge of the grid
  before anything is known.

## In practice

SARSA is preferred to Q-learning when mistakes during learning are costly, as for a robot that
learns on real hardware: it optimises the behaviour actually used, exploration and all.
Expected SARSA, which averages over the next move's probabilities instead of sampling one,
removes much of the noise and includes Q-learning as a special case. With a neural network in
place of the table, the on-policy idea leads to actor-critic methods, in which the critic
learns the value of the current policy, as SARSA does, and the actor improves the policy.
