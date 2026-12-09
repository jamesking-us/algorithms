## The idea

Shortest job first gives the best waiting times but needs to know how long each job will
run. A **multilevel feedback queue** (MLFQ) finds out by watching. It keeps several ready
queues, `queue 0` at the top, each served round robin with its own quantum, and the quanta
grow going down (1, 2 and 4 units here). The rules:

1. A job in a higher queue always runs before a job in a lower one. If a job enters a
   higher queue while a lower job runs, the lower job is preempted and goes back to its
   queue.
2. A new job starts in `queue 0`.
3. A job that uses its **whole quantum** moves down one queue: it behaves like a long,
   CPU-bound job.
4. A job that gives up the CPU before its quantum runs out, here to wait for I/O, **stays**
   in its queue: it behaves like an interactive job.
5. Every so often (`boost every`), a **priority boost** moves every job back to `queue 0`.

The three queues are in the tray. The **gantt** table has one row per job and one column per
unit of time; a cell holds the number of the queue the job was running from. A gap in a row
means the job was waiting for the CPU, waiting for I/O, or not there yet. Green marks the
unit in which a job finished.

## Why it works

Short and interactive jobs never use a whole quantum, so they stay at the top and get the
CPU as soon as they are ready, just as shortest job first would treat them. Long jobs reveal
themselves by using their quanta and sink, where they run with longer quanta and fewer
context switches. Nobody has to declare what kind of job it is.

In **An interactive job stays on top**, P1 needs 12 units of CPU and P2 runs for one unit at a
time, then waits 2 units for I/O. P1 drops to `queue 1` after its first unit and to `queue 2`
as soon as it runs a whole quantum of 2 there. P2's row is all zeros: each time its I/O ends it enters `queue 0` and preempts P1 at
once, so it waits for nothing. P1 still gets every unit P2 does not need.

**Three CPU-bound jobs sink together** shows the levels as round robin with growing quanta:
each job runs one unit in `queue 0`, then two in `queue 1`, then shares `queue 2` four units
at a time.

The boost is there for fairness. In **Two interactive jobs keep the top queue busy**, P2 and
P3 alternate, each running one unit and then waiting one unit for I/O, so `queue 0` is never
empty from time 1 to 16. P1 sits in `queue 1` for 16 units and gets nothing: rule 1 lets
interactive jobs starve a CPU-bound one. In **The same jobs with a boost every 8 units**,
the boosts at times 8 and 16 put P1 back in `queue 0`, and it runs a unit each time before
sinking again. Here the interactive jobs stop at time 17 anyway, so P1 finishes at 22 either
way; against a stream of interactive jobs that never stops, P1 would never run without the
boost, and with it P1 runs at least once in every boost period.

## Cost

Choosing the next job means finding the highest non-empty queue: O(k) for k queues, or O(1)
with a bitmap of non-empty queues. Every other step is a constant number of queue
operations, so simulating T units of time costs O(T · k) plus the check for arrivals and I/O
completions. The queues hold at most n jobs in all.

## Pitfalls

- **Gaming the scheduler.** Rule 4 rewards giving up the CPU early. A job that does
  pointless I/O just before its quantum ends stays at the top forever. Here a preempted job
  also starts a fresh quantum on its next turn. The fix used in practice is to count the
  total CPU time a job has used at its level, its allotment, and demote it when the
  allotment is spent, however the time was split up.
- **Choosing the parameters.** The number of queues, the quanta and the boost period
  interact, and there is no formula for them. Too frequent a boost and long jobs crowd the
  interactive ones; too rare and long jobs starve.
- **A job that changes behaviour.** A job that computes for a while and then becomes
  interactive is stuck at the bottom until the next boost.
- **I/O does not demote, but it does not promote either.** Only the boost moves jobs up.

## In practice

MLFQ was introduced in the Compatible Time-Sharing System in the 1960s, and its ideas run
through the schedulers of BSD Unix, Solaris and Windows, which raise the priority of threads
that wake from I/O and lower it for threads that use their whole time slice. Windows NT, for
example, keeps 32 priority levels and boosts a thread's priority after it waits for input.
Linux took a different path with proportional-share schedulers (CFS, then EEVDF), which keep
interactive tasks responsive by tracking how much CPU time each task has received rather
than by moving it between queues.
