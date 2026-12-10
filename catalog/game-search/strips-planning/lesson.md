## The idea

A **planner** is given a description of the world, the actions available, and a goal, and must
find a sequence of actions that reaches the goal. **STRIPS** (the Stanford Research Institute
Problem Solver, 1971) gave the classic way to describe such problems, still the core of the
planning languages used today.

A **state** is a set of **facts** that are true; everything else is false. In the **blocks
world** the facts are `on(X,Y)` (block X sits on block Y), `ontable(X)`, `clear(X)` (nothing is
on X), `holding(X)` and `handempty`. An **action** has three lists of facts:

- **preconditions**, which must all be true for the action to apply;
- an **add list**, facts that become true;
- a **delete list**, facts that become false.

For example `unstack(C,A)` needs `on(C,A)`, `clear(C)` and `handempty`; it adds `holding(C)` and
`clear(A)`, and deletes the three facts it needed. The four kinds of action are `pickup`,
`putdown`, `stack` and `unstack`. A goal is a set of facts, and it is reached by any state that
contains all of them; facts the goal does not mention may be anything.

The `facts` table has a column per fact. Its `goal` row ticks the goal facts, and its `state` row
ticks the facts of the state being looked at. The planner runs a **breadth-first search** forward
from the start, drawn as the `search` tree. Each node shows a state as its towers, bottom to top,
with the block in the hand in brackets (`AC (B)` is A under C, with B held), and each edge is
labelled with the action taken. Nodes **In the queue** wait to be looked at; the one
**Expanding** has its state shown in the table, is tested against the goal and then generates a
child for every applicable action leading to a state not seen before; afterwards it is
**Expanded**. When a state satisfies the goal, the path back to the root is marked **Plan**, and
the plan is carried out on the table one action at a time, with the `action` variable naming it:
the preconditions are read, the deleted facts cleared and the added ones ticked.

## Why it works

Breadth-first search looks at every state reachable in k actions before any state that needs
k + 1, so the first state found that satisfies the goal is reached by a **shortest plan**.
Skipping states already generated loses nothing: the earlier copy was reached by a plan at least
as short. The number of states is finite, so the search ends, either with a plan or having proven
that none exists.

- **sussman-anomaly**: C sits on A and B stands alone; the goal is A on B and B on C. Early
  planners that tackled one goal fact at a time failed here: putting A on B first must be undone
  to put B on C, and the reverse order buries A under C. Searching over whole states sidesteps
  the problem. The search expands all 22 states of the three-block world before reaching the
  goal, and finds the six-action plan: clear C off A, put B on C, then A on B.
- **reverse-tower**: the tower A, B, C (C on top) must become C, B, A. The plan of six actions
  takes C off, puts it down, moves B onto C and A onto B; 14 states are expanded.
- **partial-goal**: the goal is only `clear(A)`. After three actions, with C on the table and B
  still in the hand, A is clear and the goal holds; the planner stops there, because nothing else
  was asked for. The search tree is tiny: four states are expanded.

## Cost

The number of states grows explosively: the arrangements of blocks on the table number 13 for
3 blocks, 501 for 5 and tens of millions for 10, before counting the states with a block in the
hand. Breadth-first search may visit
all of them and keeps them all in memory, so it is O(S · A) time and O(S) space for S states and
A actions. Each state here is a bit set, so applying an action is a couple of bitwise operations,
but that does not change the exponential growth. Finding a shortest plan in the blocks world is
NP-hard; finding some plan is easy, and STRIPS planning in general is PSPACE-complete.

## Pitfalls

- **Goals are sets of facts, not states.** Requiring the goal state exactly over-constrains the
  problem; **partial-goal** stops as soon as its one fact holds.
- **Delete before add.** An action applied as (state minus deletes) plus adds behaves correctly
  when a fact is both deleted and added; the other order loses it.
- **Do not plan one goal fact at a time.** Achieving goals separately and concatenating the plans
  can undo earlier work, as the **sussman-anomaly** shows.
- **Uninformed search does not scale.** Breadth-first search is only feasible for toy problems.
  Real planners need heuristics.

## In practice

STRIPS lives on in **PDDL**, the language of the International Planning Competition, used to
describe logistics, robotics and scheduling problems. Modern planners such as Fast Downward
search forward like this topic but guide the search with heuristics computed automatically from
the action descriptions, for instance by solving a relaxed problem in which delete lists are
ignored. Planning of this kind schedules observations on spacecraft (NASA's Remote Agent and
EUROPA), plans moves for warehouse robots and appears in game AI as goal-oriented action planning.
