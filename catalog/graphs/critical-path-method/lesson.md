## The idea

A project is a set of tasks. Each takes a known time, and some cannot start until others
have finished: the walls wait for the wiring and the pipes, the frame waits for the
foundation. Draw each task as a node and each "must finish before" as an edge, and the
project is a directed graph without cycles. Two questions follow. How soon can the whole
project be done? And which tasks can slip a little without delaying it?

The **critical path method** answers both with two passes over the tasks in topological
order (the `order` list).

1. **Forward pass.** A task can start once the last task before it has finished. Walking
   forward, each task (orange, then blue) sets its *earliest start* and *earliest finish*
   in the table and pushes its finish time along its outgoing edges: the number beside a
   task is the earliest start found so far, and it can only grow. The largest finish is the
   `project length`.
2. **Backward pass.** Now walk the order backwards from the end of the project. A task must
   finish before the first task after it has to start; a task with nothing after it may
   finish as late as the project length. That gives each task's *latest finish* and
   *latest start*.

The difference between latest and earliest start is the task's **slack**, now the number
beside it. Tasks with no slack are **critical**: delay one by a day and the project is a
day late. Critical dependencies, joining two critical tasks with no gap between them, are
marked too, and together they trace the **critical path**.

In **Building a house: eleven tasks**, the project takes 25 days along plan, permit, dig,
base, frame, pipes, walls and paint. Ordering materials can start 6 days late without harm,
the roof 4 days, and the wiring 1: it needs 2 days to the pipes' 3, and the walls wait for
both.

## Why it works

The forward pass is a longest-path computation in a DAG: the earliest start of a task is
the length of the longest chain of tasks that must come before it. Topological order
guarantees every predecessor is final before a task is reached, exactly as in shortest
paths in a DAG. The backward pass is the same computation on the reversed graph, measured
back from the project's end.

A task has zero slack exactly when it lies on a longest chain from the start of the project
to its end: then its earliest and latest times are pinned by the same chain. So the
critical tasks are the union of all longest chains. There may be more than one: in **Two
critical paths of equal length** both S, X, F and S, Y, Z, F take 8 days, every one of those
tasks is critical, and only W has slack. Shortening X alone would not finish the project
any sooner.

## Cost

Both passes look at every task and every dependency once, and so does the topological
sort: **O(V + E)** time and `O(V)` space for the four times and the slack of each task.

## Pitfalls

- **Slack is not free time for everyone.** Slack is shared along a chain. In **Independent
  chains of tasks**, C, D and E each show 4 days of slack, but if C uses all of it, D and E
  have none left.
- **Several starts and ends.** A project may have many tasks with no predecessor and many
  with no successor, as the independent chains show. Every start task begins at 0 and every
  end task may finish at the project length; adding dummy start and finish tasks does the
  same.
- **Running the backward pass in any order.** It must visit successors first, so it walks
  the topological order in reverse. A task processed before its successors would take a
  latest finish from values that are not final.
- **Durations are estimates.** The critical path is only as good as the numbers. PERT
  extends the method with optimistic, likely and pessimistic durations.

## In practice

The critical path method was developed at DuPont in the late 1950s for plant maintenance,
at the same time as PERT for the Polaris missile programme. Every project-management tool,
from Microsoft Project to the Gantt charts in issue trackers, computes these four numbers
per task and highlights the critical path. The same calculation appears in static timing
analysis of digital circuits, where the critical path sets the highest clock rate, and in
build systems, where it bounds how fast a perfectly parallel build can be.
