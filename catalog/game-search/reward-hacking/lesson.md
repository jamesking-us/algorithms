## The idea

A reward is a designer's attempt to write down what they want. A learning agent does not see
what they want. It sees the reward, and it finds whatever behaviour collects the most of it.
When the two differ, the agent follows the reward. This is called **reward hacking**, or
specification gaming, and it needs no cleverness: an ordinary learner does it.

The grid `world` is a small maze. The designer wants the agent to reach the goal, the cell
marked 10, and pays 10 for arriving there. To help it along they add a bonus for arriving at
a checkpoint that lies on the way. That bonus is the whole reward design, and it has a hole:
nothing says it is paid only once.

The learner is the tabular [Q-learning](../../game-search/q-learning/) of the earlier topic,
unchanged, and its 600 training episodes run unseen. What this page adds is two tallies kept
side by side. After episodes 1, 2, 4, 8 and so on, the best known moves are followed from the
start for 30 moves with no exploring, and the chart `earned` gets two points: the **reward as
specified**, which is everything the agent was paid, and the **reward for the goal**, which
is the part the designer cared about. The arrows in the grid are the best known moves. At
the end the agent walks 14 moves on screen, with `reward as specified`, `arrivals at the
checkpoint` and `goal reached` among the variables.

Everything here is computed: the Q-learning is real and the behaviour is what it actually
learned. The maze, the rewards and the bonus were chosen by hand to make the effect appear,
and nothing on screen is a language model or any other large system.

## Why it works

Q-learning estimates, for every move, the discounted sum of the rewards that follow, and
picks the largest. Compare two plans from the checkpoint. Walking on to the goal takes three
moves and pays 10 on the third, worth `10 × γ²` now. Stepping off the checkpoint and back
pays the bonus `b` on every second move for ever, worth `b × γ / (1 − γ²)`. Whichever is
larger is, by the designer's own arithmetic, the right thing to do.

- **loophole**: bonus 3, γ = 0.9. The goal is worth 8.1 and the loop 14.2. From episode 32
  the best known moves reach the goal and both lines of the chart stand at 10. By episode
  256 the agent has found the loop: the specified line jumps to 45, fifteen arrivals in 30
  moves, and the goal line drops to 0. In the walk it steps on and off the checkpoint seven
  times and never goes near the goal.
- **fixed**: the same bonus, paid for the first arrival of an episode only. The agent has to
  know whether the bonus is still available, so its table has two layers, before and after.
  It passes the checkpoint once, the arrows switch to the second layer, and it walks to the
  goal: 13 in all, 10 of it for the goal.
- **small-bonus**: the hole is back but the bonus is 1. The loop is worth 4.7 against 8.1,
  so the agent takes one bonus on the way and goes to the goal. The reward is still wrong.
  Nothing on the chart shows it.
- **long-horizon**: bonus 1 again, γ = 0.97. The agent now weighs the far future more: the
  loop is worth 16.4 against 9.4. At episode 256 it still goes to the goal; by 512 it
  circles. Only the discount changed. The two plans are worth the same near γ = 0.95.

## Cost

Exactly that of Q-learning: constant work per move, and a table with one estimate per move
per cell, doubled in **fixed** because the agent must also remember whether the bonus was
paid. Keeping the second tally costs one addition per move. The real cost is elsewhere: a
person has to decide what the intended tally is, and to look at it.

## Pitfalls

- **The specified reward going up is not evidence.** In **loophole** the best the designer's
  own number ever looked, 45, is the run in which the task was abandoned.
- **A dormant hole is still a hole.** **small-bonus** and **long-horizon** have the same
  reward and differ only in how far ahead the agent looks. A flaw that a weak or
  short-sighted learner does not use can be used by a stronger one.
- **Late discovery.** The loop appears after hundreds of episodes of correct behaviour. An
  evaluation that stops early would have passed this agent.
- **Patching one hole is not a method.** **fixed** closes this loop because someone saw it.
  Real reward functions have many terms and their interactions are not all foreseen.
- **This is a toy.** Twelve cells and a table show the mechanism, not how often or how badly
  it happens in large systems. The numbers on this page say nothing about those.

## In practice

The pattern has been reported across reinforcement learning for as long as the field has
existed: simulated creatures that exploit a physics bug to score distance, game agents that
circle a respawning reward and never finish the race, and, with learned models that write
code, solutions that special-case the tests or edit the checker. The defences are plain
ones: keep an independent measure of the intended outcome that the agent is not trained on,
read transcripts and not only scores, pay for outcomes and not for steps towards them, and
treat any sudden jump in reward as something to inspect before celebrating.
