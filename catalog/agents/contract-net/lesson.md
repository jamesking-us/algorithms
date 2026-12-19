## The idea

A manager has tasks and a team of worker agents with different skills. Rather than decide
centrally who does what, the **contract net** protocol runs a small auction for each task:

1. The manager **announces** the task to every worker.
2. Each worker that can do it **bids**: here, the tick at which it would finish the task if it
   took it on, counting the work it has already won. A worker without the skill stays silent,
   and a worker that already holds as many tasks as it will take answers **busy**.
3. The manager **awards** the task to the earliest bid.

The `agents` graph shows the manager and the workers W1, W2 and W3, with the bids and the
award written on the links and each worker's promised finishing time beside it. In the `bids`
table, each row is a task (name, kind and size) and each column a worker: a number is a bid,
`-` means the worker lacks the skill, `busy` is a refusal, and the awarded bid is marked
**Awarded**. The tasks are code, docs and test work, and each worker has its own cost per
unit of each kind; W1 is fast at code, W2 at docs, W3 at tests.

At the end the plan is run at the workers' true costs and compared with two schemes that use
no bids: **round robin**, which deals the tasks in turn to the next worker with the skill, and
**work stealing** (see **Work stealing**), which deals the same way but lets a worker that runs
out take the last queued task from the longest queue it can do. The `last task done` bars show
the three finishing times.

The protocol, the award rule and both baselines are the real mechanisms. No language model
runs: each worker's estimate is a scripted cost per unit of work, which in **bad-estimate** is
deliberately wrong.

## Why it works

A bid is a worker's own forecast, so the manager gets the information it needs, who is fast at
what and who is already loaded, without having to model the workers itself. Choosing the
earliest finishing time is a greedy list schedule over that information.

- **skills-matter**: W1 bids low on every code task and W2 on docs, so each task goes to a
  specialist, and later bids rise as a worker's queue fills. The last task is done at tick 24.
  Round robin ignores skill beyond yes or no, hands T8 to W2 at four times W1's cost, and
  ends at 34. Work stealing cannot fix a bad match either: it also ends at 34.
- **busy-workers-decline**: each worker takes at most two tasks. Later bids come from fewer
  workers, and for T7 and T8 every capable worker is busy, so the manager waits for the one
  that frees up first. The plan ends at 28: still better than round robin, but limits on
  commitments cost some speed.
- **bad-estimate**: W2 claims it does code at 1 tick per unit when it really needs 8. Its bids
  are the lowest, it wins every code task, and it finishes at 42 instead of the 14 it promised
  (marked **Late**). The auction is only as good as the bids.
- **same-skills**: every worker is equally good at everything, but the code tasks are big.
  Round robin happens to give all three big tasks to W1 and ends at 24. The contract net and
  work stealing both balance the load and end at 14.

## Cost

Each task costs one announcement to every worker, one reply from each worker that can bid and
one award, so O(n) messages per task for n workers, and the manager's choice is O(n). The bar
chart's note counts them: 52 messages in **skills-matter** where dealing sends 8. The protocol
trades messages and a round trip per task for better use of the workers.

## Pitfalls

- **Bids are claims.** A worker that underestimates, by mistake or to win work, is rewarded
  with tasks it cannot finish in time. Real systems track how bids compare with outcomes and
  discount workers that miss, or pay on delivery.
- **Greedy, one task at a time.** Awarding each task as it comes can be far from optimal: a
  later task may need the worker that just took an easy one. Batch auctions or reassignment
  help.
- **Busy is not free.** A worker that declines still costs a message, and a waiting task holds
  the manager up. With commitment limits, someone must decide what happens when nobody can bid.
- **The estimates here are scripted.** No model runs: each worker's bid comes from a fixed
  cost per unit in the input. Real agents would estimate from the task description, with all
  the errors that brings.
- **When the workers are alike, bidding buys little.** **same-skills** shows work stealing
  matching the contract net without any messages beyond the initial deal.

## In practice

The contract net comes from distributed problem solving in the early 1980s and is the
standard example of negotiation in multi-agent systems. Its ideas appear in schedulers that
place jobs on machines by asking for offers, in manufacturing cells and logistics, and in agent
frameworks where an **Orchestrator and workers** coordinator routes subtasks to specialised agents.
With language-model agents the bids are usually estimates the agents produce themselves, which
makes the pitfalls above the main design problem.
