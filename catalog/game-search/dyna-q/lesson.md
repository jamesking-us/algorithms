## The idea

Q-learning (see that topic) keeps a value Q(cell, move) for every move in every cell and,
after each real move, nudges that one value towards the reward plus the discounted value
of the best move from where the move led:

  Q(s, m) ← Q(s, m) + α · (r + γ · max Q(s′, ·) − Q(s, m))

It learns only from moves it actually makes, one update per move. News that the goal is
good travels back through the maze one cell per visit, so the first episodes are long
random walks.

**Dyna-Q** adds a **model** of the world: a table recording, for every move the agent has
made, where it led and what it earned. After every real move it makes **n planning
updates**: each picks a move it has made before, at random, asks the model what happens,
and applies exactly the same Q-learning update as if the move had been made again. Real
experience is reused n more times, so value spreads through the remembered part of the
maze between real moves. With n = 0 Dyna-Q is plain Q-learning.

What is real and what is a stand-in: the maze is a small grid with a goal worth 1; every
other move earns 0, and a move into a wall or the edge leaves the agent where it is. The
model is a lookup table, which works because this world is deterministic. Exploration
(ε-greedy) and planning both draw from a seeded generator. The Q-learning updates, the
model and the planning are the real algorithm.

Three agents, with n = 0, 5 and 50, learn side by side on the same maze from the same
seed; one is drawn. On screen the grid *maze* shows the start, the goal and an arrow in
every cell where the drawn agent's best move has a positive value. The table *model*
(for an agent that plans) gains a row for every cell the agent has moved from, giving where
each tried move led; an entry that experience later corrected is marked. The chart *steps
per episode* (logarithmic) compares the three agents against the shortest path.

## Why it works

The first three inputs are the same run; each draws a different agent.

**No planning (n = 0) drawn: plain Q-learning needs many long episodes** takes 170, 238,
110 and 192 moves in its first four episodes, where the shortest path is 8. In the first
episode the only value it learns is that of the move into the goal: arrows appear one cell
at a time, along the paths it happened to walk.

**Five planning steps per move drawn, with its model: the goal's value spreads between
moves** needs 49 moves the first time and 10 by the third episode. Every real move is
followed by five replays of remembered moves, so once the goal has been reached, the value
of the move into it is copied backwards along remembered moves during the next steps,
without walking them. The model table shows what is being replayed.

**Fifty planning steps per move drawn: close to the shortest path after two episodes**
takes 26 moves, then 13, then near 8. Over twenty episodes the three agents make 982, 269
and 210 real moves. Planning costs computation, not experience: n = 50 does ten times the
updates of n = 5 per real move.

**The maze changes: the shortcut closes and a wall opens, and the model is wrong until
experience corrects it** blocks the short route on the right at episode 9 and opens a
longer one on the left; the shortest path goes from 5 moves to 9. The agents' Q values and
models still describe the old maze, so all three walk into the new wall. A real move into
it corrects that model entry (it is marked), and planning then spreads the bad news. With
n = 50 the next episode takes 38 moves and the one after 9. With n = 5 it takes four
episodes (500, 500, 397, 104 moves). Without planning the agent is still stuck at the 500-
move limit after sixteen episodes: every visit lowers the blocked move's value only a
little.

## Cost

| Per real move | Q-learning | Dyna-Q |
|---|---|---|
| Updates | 1 | 1 + n |
| Memory | Q: cells × moves | Q plus the model: one entry per move tried |
| Real moves to learn a maze | many | far fewer as n grows |

Planning trades computation for experience. When real experience is slow, risky or
costly (a robot, a game against people), that is a good trade; in a fast simulator plain
Q-learning on more episodes may be just as good.

## Pitfalls

- **The model is only as good as the experience behind it.** After the maze changes,
  planning confidently replays the old maze. Here the new opening on the left is not even
  in the model until an exploratory move finds it; Dyna-Q+ adds a bonus for moves not tried
  in a long time to make the agent look again.
- **A table only works for a small, deterministic world.** With randomness the model must
  store distributions, and with many states it must be a learned function, whose errors
  planning then amplifies.
- **Uniform replay wastes updates.** Most planning steps replay moves whose values will
  not change. Prioritized sweeping replays first the moves leading into cells whose value
  just changed.
- **Ties and arrows.** Cells whose moves are all still valued 0 show no arrow; their best
  move is a tie broken at random.
- **One seed.** The three agents share a seed, but their random choices diverge after the
  first step; the numbers here are one run, not an average.

## In practice

Dyna is the original form of model-based reinforcement learning: learn a model from real
experience and use it to generate more. The same pattern, a replay of stored experience
interleaved with real steps, survives in experience replay for deep Q-learning, and
learned models used for planning are central to modern systems that plan by searching
inside a learned model, such as tree search with a policy prior (see that topic). Value
iteration and policy iteration show the other extreme: planning with a complete, known
model and no experience at all; TD(0) learning and SARSA are the model-free relatives of
Q-learning.
