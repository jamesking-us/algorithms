## The idea

[Policy gradient](../../game-search/policy-gradient/) learns a policy directly: play an
episode to the end, then make each move more or less likely according to the return that
followed it. It has two weaknesses. It has to wait for the episode to finish, and the return
is a noisy signal, since it mixes the effect of one move with the luck of every move after
it.

[TD learning](../../game-search/td-learning/) learns something different: a **value** for
every state, the return to expect from there. It learns after every step, by comparing its
guess for this state with the reward received plus its guess for the next.

**Actor-critic** runs both and lets the second teach the first.

- The **actor** is the policy. Here it is a table of preferences, one per move per cell,
  turned into probabilities by a softmax.
- The **critic** is the value table, one number per cell.

After every single move, compute the **temporal-difference error**

`error = reward + discount × value(next cell) − value(this cell)`.

It is the critic's surprise: positive if the move turned out better than the critic expected
of this cell, negative if worse. The critic moves its value for this cell a fraction of the
way towards being right. The actor uses the same number as its learning signal: a positive
error makes the move just made more likely, a negative one less likely.

The agent pays 1 for every step and has to get from the bottom-left corner to the
bottom-right, round a wall. The grid `policy` shows the likeliest move in each cell and the
grid `critic` the value. The first episode is shown move by move, with `TD error` after
every step. After that the grids are brought up to date after episodes 4, 16, 64 and 256.
The plot `return` is the average return over every eight episodes. At the end the likeliest
moves from the start are followed and highlighted.

Everything is computed by the code on screen: every episode is really played and both
tables really are updated by these rules. The scale is what is small. Real actor-critic
systems put neural networks where the two tables are.

## Why it works

Subtracting the critic's value turns "how good was what followed?" into "how much better
than usual was it?". That is the baseline of the policy-gradient lesson, with the best
baseline there is: one that depends on the state. Using the critic's guess for the next
cell in place of the rest of the episode removes the luck of all later moves from the
signal. The price is that the signal is only as good as the critic.

Play **short-path**. In the first episode nearly every error is close to −1: the critic
starts at zero, each step costs 1, and each visited value drops a little. As episodes pass
the `critic` grid fills in with the cost of getting to the goal from each cell, most
negative far from the goal. Once those values are roughly right, a step towards the goal
lands in a cell with a better value than the critic expected and gets a positive error; a
step into a wall gets a negative one. The average return goes from −18.6 over the first
eight episodes to −5.0 by episode 48 and −3.6 by episode 56, and then hovers a little below
−3 for the rest of the run. The shortest path has three steps, so −3 is the best possible.
Over seeds 1 to 30 the likeliest moves end on the three-step path every time.

**reinforce** runs REINFORCE, with no baseline, from the same seed at the same actor rate,
and charts both. Its curve lies flat at −24, the cost of an episode that runs out of steps.
Every return is negative, so every move made is pushed down, and by as much as 24 times the
rate where actor-critic's errors are near 1. Within a few episodes the cell above the start
prefers "down" with probability close to 1, and the start cell comes to prefer "up": the
two arrows point at each other in the final `policy` grid. The agent bounces between the two
cells, and a softmax that is that sure of itself has a gradient near zero, so the updates
that could undo it are tiny. Over the thirty seeds REINFORCE ends on the three-step path 19
times. (This input shows the REINFORCE agent in the grid, so there is no `critic` grid.)

## Cost

One update of the critic and one of the actor per step: `O(e · L)` for `e` episodes of at
most `L` steps, with a softmax over the moves inside each. Memory is the two tables. The
cost per step is the same as REINFORCE's. The gain is in the number of episodes needed,
and in not having to store the episode.

## Pitfalls

- **The critic has to keep up.** **slow-critic** cuts the critic's rate from 0.2 to 0.002.
  The values barely move from zero, so every error stays near −1 whatever the move, and the
  actor is told only that everything is bad. The curve is still near −13 at episode 160,
  a hundred episodes after **short-path** had settled, and only 22 of the thirty seeds end
  on the three-step path. The usual rule is that the critic should learn faster than the
  actor.
- **A wrong critic misleads.** The error is measured against the critic's own guesses.
  While they are wrong the actor is pushed the wrong way with full confidence. This is bias
  bought in exchange for lower variance, and with function approximation it does not always
  wash out.
- **A moving target.** The critic estimates the value of the current policy, and the actor
  keeps changing the policy. Both rates too high and the two chase each other.
- **Exploration can die.** The softmax keeps every move possible, but a preference pushed
  far enough makes the others vanishingly rare, as the REINFORCE run shows. Real systems
  add a bonus for keeping the policy spread out.
- **What this page leaves out.** With tables, each cell is learned separately. With
  networks, an update for one state changes the answers for others, and most of the
  engineering in real systems is about keeping that stable.

## In practice

Actor-critic is the standard shape of modern policy learning. Systems that run many copies
of the agent in parallel and update a shared actor and critic, trust-region and clipped
methods that limit how far one update may move the policy, and the continuous-control
methods used for robot locomotion are all actor-critic with different choices for the
error signal. A common refinement blends the one-step error used here with longer stretches
of real reward, to trade the critic's bias against the return's variance. The same division
of labour appears in game-playing systems that pair a policy network with a value network.
