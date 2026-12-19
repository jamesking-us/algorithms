## The idea

A **spinlock** protects a short critical section: a thread that finds the lock taken does not sleep,
it keeps checking ("spins") until the lock is free. How the lock is built decides who gets it next.
**Read-copy-update** (RCU) goes further and lets readers in with no lock at all.

The threads here are simulated. A fixed **schedule** says which thread takes the next step, one
shared-memory operation at a time, so every interleaving is repeatable; after the schedule, the threads
take turns. The `threads` table shows what each one is doing (marked by state), how many times it has
finished, and how many steps it has spent spinning. The `times acquired` chart counts acquisitions over
the steps. Atomic instructions are modelled as single steps; caches, timing and the operating system
are not modelled at all.

- **Test-and-set**: one atomic instruction writes 1 into the `lock` flag and returns the old value; 0
  means the lock was free and is now yours. Whoever tries first after a release wins.
- **Ticket lock**: a thread takes a number with an atomic fetch-and-add on `next ticket`, then waits
  until `now serving` reaches it. Releasing adds one to `now serving`. First come, first served.
- **MCS lock**: each waiting thread appends its own node to the `queue` with one atomic swap of `tail`,
  links itself behind its predecessor, and spins on a flag in **its own node** (1 while waiting). The
  holder hands over by setting its successor's flag to 0.
- **RCU**: readers follow the `current` pointer into the `versions` list without taking any lock. The
  writer copies the current version, changes the copy, publishes it with one pointer store, and frees
  the old version only after a **grace period**: once every reader that might hold it has finished. The
  `sees` column and the reader pointers show which version each reader holds.

## Why it works

A lock is correct if two threads are never in the critical section together. All three locks are; they
differ in **fairness**, and in how much the spinning costs.

- **test-and-set**: T0 releases and, given the next step, takes the lock straight back. T1 spins 6
  times and gets nothing until T0 has finished all three rounds. The lock is correct and still lets a
  thread starve. On real hardware this is common, not contrived: the thread that just released has the
  lock's cache line and is fastest to retake it.
- **ticket**: the same schedule, and now the two threads alternate. Each release serves the next
  ticket, so a thread waits for at most the threads that came before it.
- **mcs**: T0 takes the lock, then T1 and T2 swap the tail in turn. T1 links itself behind T0 and
  spins on its own node until T0 hands over. T1 then finishes its critical section before T2 has
  linked: the tail is T2's node, but T1's node has no successor yet, so T1 must wait for the link
  before it can hand over. Each thread spins only on its own node.
- **rcu**: both readers are reading v1 when the writer publishes v2. A reader that starts afterwards
  sees v2, but v1 must stay until both have left: the writer spins 4 steps in the grace period, then
  frees v1.
- **rcu-no-grace-period**: the same schedule with the wait removed. The writer frees v1 while two
  readers still hold it, and they go on reading freed memory (marked unsafe). Nothing crashes in the
  simulation; in a real program the memory may already hold something else.

## Cost

Taking a free lock costs one atomic operation in each design: a test-and-set, a fetch-and-add or a
swap. The difference is in the waiting. Under contention, every test-and-set spin is an atomic write,
which takes the cache line away from every other core: the traffic grows with the number of waiters
(see **MESI cache coherence**). A ticket lock spins with plain reads, but every waiter rereads `now
serving` after each release. MCS waiters each spin on their own node, so a release touches one other
core: O(1) traffic per hand-over.

RCU readers pay almost nothing: no atomic operation and no write to shared memory. The writer pays: a
copy, and a wait for the grace period, which may be long. RCU suits data read far more often than it is
written.

## Pitfalls

- **Correct is not fair.** Test-and-set provides mutual exclusion but no bound on waiting.
- **Fair locks convoy.** With a ticket or MCS lock, if the next thread in line is not running (its core
  was given to another program), everyone behind it waits too.
- **The MCS release has a race** (**mcs**): between a thread's swap and its link, its predecessor sees no
  successor. The release must compare-and-swap the tail and, if that fails, wait for the link.
- **RCU without a grace period is a use-after-free** (**rcu-no-grace-period**). Readers must also not
  hold a version across a point where they block, or the grace period never ends.
- **This simulation is not a measurement.** Steps here are abstract; real spin times depend on caches,
  the number of cores and the scheduler, and the step counts in the final note only compare the
  mechanisms on these schedules.

## In practice

Ticket locks were long the default spinlock in operating system kernels, and queued locks derived from
the MCS design of Mellor-Crummey and Scott (1991) replaced them for heavily contended cases. RCU, by
McKenney and Slingwine, is used throughout operating system kernels for routing tables, file system
lookups and lists of modules, where readers vastly outnumber writers. Locks built from plain reads and
writes, without atomic instructions, are in **Peterson's algorithm** and **Bakery algorithm**; a lock
that admits many readers at once is the **Readers-writers lock**; and the **Lock-free queue** avoids
locks altogether with compare-and-swap.
