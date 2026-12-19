## The idea

**STRIPS planning** is given a goal and searches over actions for any sequence that reaches
it. A **hierarchical task network** (HTN) planner is given a **task** instead, here
`travel(home,office)`, together with **methods**: recipes that say how a compound task can be
done in terms of smaller tasks. Travel has three methods, tried in this order:

- **by taxi**, if the fare (a base charge plus the distance) can be paid: one `taxi` action;
- **on foot**, if the distance is at most 2: one `walk` action;
- **by train**, if the nearest stations to the start and the destination differ: travel to
  the first station, `buy` a ticket there, take the `train`, then travel from the second
  station to the destination.

Two of those subtasks are `travel` again, so methods apply recursively. Decomposition stops at
**primitive actions** (`walk`, `taxi`, `buy`, `train`), each with preconditions on the state
and effects on it. The planner works left to right: it decomposes the first task on its
agenda, applies actions to the current state as it reaches them, and when something later
fails, **backtracks** to the most recent choice and tries the next method.

The `decomposition` tree grows as the planner works. A task being expanded is marked
**Expanding**, its methods hang below it as `by taxi`, `on foot` and `by train`, the method
being tried is **Method chosen**, and the method's subtasks hang below that. Finished tasks
are **Done** and abandoned ones **Failed**. The `state` table shows where the traveller is,
the cash left and whether a ticket is held, and the `plan` stack holds the actions committed
so far, popping when the planner backs up.

The planner is a real total-order HTN planner with chronological backtracking. The domain
is invented: a few places with distances, two or three stations, and prices in whole units.
At the end a breadth-first search over the same actions without any methods runs for
comparison, and only its count of expanded states is shown.

## Why it works

Methods encode what an expert already knows: a long trip is a train ride with a short leg at
each end. The planner never considers walking from the cafe to the park on the way to the
office, because no method mentions it. Search happens only among the methods of each task,
and preconditions prune most of them immediately.

- **backtrack**: with 12 in cash, the taxi to the office costs 33 and the office is too far to
  walk, so the planner takes the train. For the first leg, home to station A, the taxi is
  tried first and costs 4, which leaves 8, and `buy(A)` needs 10. That action fails, the
  planner backs up to the leg's choice, walks instead, and the plan is walk, buy, train, walk:
  9 tasks expanded where a flat search expands 30 states.
- **bigger-town**: ten places and three stations. The methods go straight to the plan, taxi
  to A, buy, train to B, taxi to the office, in 7 tasks. The breadth-first search over the bare
  actions expands 105 states, because every place is a taxi ride from every other and each
  ride leaves a different amount of cash.
- **backtrack-across-the-trip**: the office is 3 from station B, too far to walk. Taking the
  taxi to A at the start leaves too little for the taxi at the end, and the failure appears
  only at the last leg, which has no method that works. The planner backs up across the train
  ride to the first leg, walks to A to save the fare, and has enough for the final taxi.
- **no-plan**: with 6 in cash no ticket can be bought, whichever way the traveller reaches the
  station. Every method fails, and the planner reports that the task cannot be done. The flat
  search also fails, after exploring all 12 states it can reach.

## Cost

Without backtracking, planning visits each task of the final decomposition once. Each failure
re-plans everything after the choice it returns to, so the worst case is exponential in the
depth of the decomposition, O(m^d) for m methods per task and depth d. In practice good method
order and preconditions keep backtracking rare, which is why HTN planners scale to domains
where a flat search would not. The flat search's cost depends on the number of reachable
states, not on the structure of the task.

## Pitfalls

- **The planner can only find plans its methods describe.** If no method mentions a bus,
  the planner will never take one, however cheap. Flat search finds anything the actions
  allow; HTN planning finds what the domain author anticipated.
- **Method order is a preference, not a guarantee.** Trying the taxi first makes the planner
  prefer it, but the plan found is the first that works, not the cheapest. Optimising needs
  costs and branch and bound on top.
- **Chronological backtracking can be slow.** In **backtrack-across-the-trip** the failure at
  the end is caused by a choice at the start, and everything in between is redone.
- **Recursive methods can loop.** A method for travel that calls travel between the same two
  places would never end; real domains need preconditions that guarantee progress.
- **The domain is a toy.** Distances, fares and the walking limit are invented numbers, and
  the state is just a place, an amount of cash and a ticket.

## In practice

HTN planning is used where experts can write down how tasks are done: game characters that
plan patrols and attacks, logistics and evacuation planning, manufacturing process plans,
and the orchestration of web services and cloud deployments. The same decompose-and-refine
shape appears in agent systems that break a request into subtasks (see **Orchestrator and
workers**), though those usually decompose with a model rather than with written methods.
**Forward and backward chaining** and **Prolog-style resolution** search over rules in a
similar depth-first way.
