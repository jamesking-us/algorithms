## The idea

A workflow that runs for hours will, sooner or later, be interrupted: the machine restarts, the
process is killed, a deployment replaces it. A **long-running agent** is such a workflow. When the
process dies, everything in its memory dies with it, but the things it did to the outside world
stay done: the card was charged, the message was sent. Starting again from the beginning does them
a second time.

**Durable execution** makes the workflow survive its process. After every step, the step's result
is written to a log that outlives the process. Each record is a **checkpoint**: a point the
workflow can be restored to. After a crash the workflow starts again from the top, but each step
first looks in the log. If its result is there, the step is not run; the recorded result is handed
back as if it had just been computed (replay). Only steps with no record really run. The same
records allow a deliberate step backwards, a **rollback**: return to an earlier checkpoint, drop
the records after it, and undo what those steps did.

On screen the same order workflow of five steps runs twice. First **without log**: `runs` counts
how often each step's side effect really happened, and `result` is what the step returned. Then
**with log**, beside the **log** table, which gains a row as each step is recorded (**Logged**).
After a crash, results taken from the log are marked **Replayed from the log**, and a `runs` cell
turns **Side effect repeated** if a step's effect happened more than once. `process starts` counts
the restarts.

What is real and what is not: the log, the replay and the crash points are the real mechanism. The
steps are stand-ins: no card is charged and no model is called. A step only counts its runs and
returns a number that is different on each run (101 the first time, 102 the second), standing for
the fact that a model call or a tool call repeated after a crash need not return what it returned
before.

## Why it works

Replay rebuilds the lost memory from the log. Since every finished step hands back exactly the
result it produced the first time, the restarted workflow arrives at the crash point in the same
state as the process that died, without having touched the outside world. This needs the workflow
code between the steps to be deterministic: given the same step results it must make the same
decisions.

- **A crash before the fourth step**: without a log, the restart runs the first three steps again,
  so stock is reserved twice, the card charged twice and the receipt sent twice. With the log,
  the restart replays three steps and really runs only the last two. Every `runs` cell is 1.
- **Two crashes**: without a log the early steps run three times. With it, the first restart
  replays two steps and the second replays four; each restart resumes further on.
- **A crash after the card is charged but before that is logged**: the side effect has happened
  and the record has not been written. The restart finds no record for `charge card` and runs it
  again: 2 runs, even with the log. The log gives at-least-once execution of a step, never
  exactly-once. Exactly-once effects need the step itself to be safe to repeat (idempotent), for
  example by sending the same payment identifier both times so that the payment service ignores
  the second.
- **No crash, a rewind**: checkpoints also allow going back on purpose. After `book courier` the
  workflow is rewound to the checkpoint after `reserve stock`. The three later steps are undone,
  newest first (`undone`), their records are dropped, and they run again. This is the rollback,
  and it shows the limit of one: dropping log records is easy, but the effects must be undone by
  real compensating actions (a refund, a cancellation), and some effects cannot be undone at all.

## Cost

One durable write per step, and the write must reach stable storage before the next step starts,
or a crash can lose it. For steps that are model calls or network requests, taking seconds, a
write of a few milliseconds is negligible. Replay after a crash reads one record per finished step
and does no real work, so recovery takes time proportional to the length of the log; very long
workflows shorten it by saving a snapshot of the state and replaying only from there. The log
grows with the workflow and holds every result, which for an agent means every model reply and
tool result.

## Pitfalls

- **Assuming the log makes steps exactly-once.** The gap between a side effect and its record
  cannot be closed from inside the workflow. Make steps idempotent.
- **Non-deterministic workflow code.** If the code between steps reads the clock, draws a random
  number or calls a model directly, replay takes a different path from the original run and the
  log no longer matches. Everything non-deterministic must itself be a logged step. A model call
  is the clearest example: asked again, it may answer differently, so its reply must be recorded
  and replayed, never regenerated.
- **Changing the workflow while runs are in flight.** A log written by the old code is replayed by
  the new code. If steps were added or reordered, the records do not line up.
- **Treating rewind as undo.** Restoring files and conversation state to a checkpoint does not
  recall an email or reverse a payment.
- **Logging too coarsely.** One record for an hour of work means an hour is repeated after a
  crash. Steps should be small enough that repeating one is cheap.

## In practice

Workflow engines built on this idea run order processing, payments and data pipelines, and agent
frameworks use the same technique to let an agent pause for human approval or survive a restart
and continue where it stopped. Coding agents keep checkpoints of files and conversation so that a
user can rewind a session that went wrong. The underlying technique is the write-ahead log of
databases, applied to the steps of a program.
