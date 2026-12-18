## The idea

[Q-learning](../../game-search/q-learning/) learns how much every move is worth and then acts on the best
estimate. A **policy gradient** method skips the estimates. It learns the policy itself: for
every cell, a probability for each of the four moves. It tries the policy out, sees how much
reward a whole walk collected, and makes the moves of a good walk more likely and those of a
bad walk less likely.

The agent keeps one number, a *preference*, for every move in every cell. A **softmax** turns
the four preferences of a cell into probabilities: each move gets a share proportional to
`exp(preference)`. The table `policy` shows those probabilities in percent, one row per cell
(named by row and column) and one column for each of ↑ → ↓ ←. All preferences start at 0, so
every row starts at 25, 25, 25, 25. The grid `world` shows the likeliest move of each cell as
an arrow.

One round of learning, the algorithm called REINFORCE, goes like this:

1. Walk one **episode** from the start, drawing every move at random from the current
   probabilities, until the goal or a limit of 24 moves.
2. For every step of the walk, work out the **return**: the reward collected from that step
   to the end of the episode.
3. For every step, shift the preferences of its cell: the move that was made by
   `rate × return × (1 − p)`, each other move by `rate × return × (−p)`, where `p` is that
   move's current probability.

Here every move costs 1 and the goal pays nothing extra, so returns are negative: −3 for the
shortest walk, −24 for a walk that never arrives. The first episode is shown move by move.
After that the table is brought up to date after episodes 4, 16, 64 and 256, and the chart
`return` shows the average return of each 8 episodes. At the end the likeliest moves are
followed from the start and marked.

What is real here and what is not: the sampling, the returns and the update are the real
algorithm, computed in full. The policy is a table of 36 numbers where a practical system has
a neural network, and the world is a 3 by 4 grid drawn by hand to make the effect visible.

## Why it works

The quantity to improve is the average return of an episode. Its gradient with respect to a
preference cannot be computed directly, because it depends on the world, which the agent does
not know. But it can be *sampled*: the gradient equals the average, over episodes, of the
return times the gradient of the log-probability of the moves made. For a softmax that
log-probability gradient is `1 − p` for the move made and `−p` for the others, which is step 3.
Each update is a noisy estimate of the true gradient, and many small steps along noisy
estimates still climb.

In **short-path** the rate is 0.02. With all returns negative, every move made is pushed
down, but moves in long walks are pushed down further than moves in short ones, so the moves
of short walks gain relative to the rest. The chart rises from −20 to about −3.4, and the
bottom row ends at 92%, 87% and 92% for →. The cells along the top keep rows close to 25:
the policy stopped going there, so nothing more was learned about them.

**rate-too-high** uses 0.05 and the same random numbers. One 24-move walk now moves the
preferences a long way: after 4 episodes the start cell reads 98% for ↑, and by episode 16
the cell above it reads 100% for ↓. The agent steps back and forth between the two, every
episode returns −24, and the chart is a flat line. It does not recover. When `p` is close to
1 the move made is hardly changed, because `1 − p` is close to 0. Any other move, on the rare
occasion it is drawn, is followed by the same long walk and takes nearly the full push down.
The rare moves get rarer.

**baseline** keeps the rate at 0.05 but subtracts a **baseline** from every return before
using it: the average of all returns seen in earlier episodes, shown as the variable
`baseline`. A return is now judged against what is usual. Moves followed by a better return
than average are pushed up, those followed by a worse one are pushed down, and the pushes
are about half the size. The start is rough here too: after 16 episodes the start cell reads
90% for ↓, a move into the edge, and the chart touches −24. But the first short walks to the
goal now push their moves up strongly, and the chart climbs to about −3.1. Subtracting a
number that does not depend on the move made leaves the average gradient unchanged; it only
removes noise.

## Cost

An episode of `T` moves costs O(T) to walk and O(T) to learn from, with four preferences
touched per step. Memory is one preference per move per cell. The expensive part is the
number of episodes: each one is used for a single update and then thrown away, where
Q-learning learns from every move as it is made.

## Pitfalls

- **One run proves little.** The three inputs share a seed. Over seeds 1 to 30 in this world,
  the rate 0.05 without a baseline ends on the 3-step path in 19 runs and with the baseline
  in 29; this repository's tests check those counts. Other worlds would give other counts.
- **The gradient is noisy.** Two walks that differ by luck give very different returns. This
  is why the rate must be small and why the baseline helps.
- **Saturation is permanent.** A probability driven to 0 or 100 early stays there, as in
  **rate-too-high**. Practical methods add a bonus for keeping the policy spread out.
- **Only complete episodes teach anything.** The return is not known until the walk ends, so
  a task with no end, or with very long episodes, needs a different method.
- **The grid is a stand-in.** Nine cells and a table say nothing about how the method behaves
  with a large network and long tasks, except that the same three problems appear there.

## In practice

Policy gradients are the usual way to train a policy that is a neural network with reward
as the only signal, including fine-tuning language models on a reward. The plain version
shown here is rarely used as is. Common refinements replace the running-average baseline
with a learned estimate of the value of each state (the actor-critic family), limit how far
one update may move the policy, and reuse each batch of episodes for several updates.
[Multi-armed bandit](../../game-search/multi-armed-bandit/) is the same problem with a single state.
