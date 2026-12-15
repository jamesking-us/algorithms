## The idea

A job too large for one agent is first broken into tasks (**task decomposition**), and the tasks
are rarely independent: the interface cannot be tested before it is written, and nothing ships
before everything is tested. Writing down which task needs which gives a **task graph**: a node per
task and an edge from each task to those that depend on it. Producing that graph before any work
starts is **planning**, and keeping the planning separate from the doing, so that one call draws
up the plan and others carry it out, is the **plan-and-execute** pattern.

The plan is then worked by **parallel agents**. They coordinate through a **shared task list**: a
task goes on the list when everything it depends on is done, and an agent with nothing to do takes
the task at the head of the list. No agent is assigned work in advance, and no agent needs to know
what the others are doing. A pool of agents drawing on one list in this way is a small **agent
fleet**.

On screen the **tasks** graph is the plan for a small release: `spec`, then `schema`, `api` and
`ui`, then a migration and tests, then `release`. Nodes are coloured **Ready**, **Running**,
**Done** or **Failed**. The **task list** holds the tasks that are ready and unclaimed. The
**board** shows each task's state, the agent that took it, when it started and ended, and how many
attempts it needed. `time` is the clock, which jumps from one finish to the next. At the end the
**pool** table gives the finish time of the same plan with one, two and three agents and with no
limit, with **This run** marked.

What is real and what is not: the graph, the list, the claiming rule and the clock are the real
mechanism. The agents are stand-ins that do no work: a task takes exactly the duration the input
gives it, and an attempt fails only where the input says so. The plan itself is also given; no
model drew it up. Durations are in arbitrary units.

## Why it works

Two rules keep the schedule correct. A task is put on the list only when its last dependency
finishes, so nothing starts early. A task is removed from the list by the agent that claims it, so
nothing is done twice. Everything else follows: an idle agent and a ready task never wait for each
other, so the pool is as busy as the dependencies allow.

- **One agent**: tasks are done one after another in the order they become ready, and the plan
  takes the sum of the durations, 22.
- **Two agents**: after `spec`, three tasks are ready and two agents take `schema` and `api`;
  `ui` waits on the list until time 5. The plan finishes at 13.
- **Three agents**: all three start at time 2, and the plan finishes at 10. The `no limit` row is
  also 10. That floor is the longest chain of dependent tasks: `spec`, `ui`, `ui test`,
  `release` take 2 + 5 + 2 + 1 = 10 however many agents there are, because each must wait for the
  one before.
- **The first attempt at one task fails**: with two agents, `api` fails at time 6 and goes back on
  the list; an agent claims it again at 8, and the plan ends at 16 where the run without the
  failure ended at 13. No one had to notice the failure and reassign the task. Returning it to
  the list was enough, and that is the main reason to coordinate through a list.

## Cost

Two numbers bound the finish time: the total work divided by the number of agents, and the longest
chain of dependencies. No pool can beat either. Going from one agent to two saves 9 units here, a
third saves 3 more, and a fourth saves nothing. The same shape appears in every plan: speedup
flattens once the pool is wider than the graph. More agents also cost more in ways this topic does
not show, since each needs its own instructions and context, and their results must be combined.
The simulation itself is cheap: each task is posted and claimed once per attempt, and each edge is
looked at once.

## Pitfalls

- **Taking fixed durations for agent behaviour.** Real agents take unpredictable time and fail in
  unpredictable ways, including finishing a task wrongly while reporting success. A real task list
  needs a check before a task counts as done, and a limit on retries.
- **A plan with a cycle.** If two tasks each wait for the other, neither is ever ready and the run
  never ends. Check that the graph has no cycle before starting.
- **Missing edges.** Two tasks that are marked independent but touch the same files will run side
  by side and collide. The graph only protects against the dependencies that were written down.
- **Two agents claiming one task.** Here claiming is a single step. With real agents sharing a
  file or a database, taking a task must be atomic, or two agents will do the same work.
- **The head of the list is not always the best choice.** Taking tasks in the order they became
  ready is simple, but a pool smaller than the number of ready tasks does better by taking first
  the task with the longest chain behind it.
- **Planning everything in advance.** A fixed plan cannot react to what the work reveals. Real
  systems let agents add tasks to the list as they discover them.

## In practice

Systems that run several coding agents on one repository keep a task list of this kind: a planner
writes tasks with their dependencies, workers claim them, and a finished task releases the ones
blocked on it. The same mechanism, without the agents, is how build systems and workflow engines
decide what can run next, and the bound by the longest chain is the critical path of project
planning.
