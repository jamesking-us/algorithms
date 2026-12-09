## The idea

Processes ask for resources (memory, devices, locks) while they run and give them back only
when they finish. If each holds part of what another needs, they can deadlock. Dijkstra's
**banker's algorithm** avoids that: each process declares in advance the most it will ever
claim of each resource, and a request is granted only if the system stays in a **safe
state**, one with some order in which every process can still get its maximum and finish.
Like a banker with a fixed amount of cash, the system lends only if it can be sure that every
customer can eventually be paid in full.

On screen, `allocation` is what each process holds, `max` its declared maximum, and `need`
the difference, what it may still ask for. The `available` table's first row is what is free
now. The **safety check** copies it into the `work` row and looks for a process whose whole
`need` row fits into `work`. Such a process can run to completion and return everything it
holds, so its row turns green (**Can finish**), its allocation is added to `work`, and it
joins the `safe sequence` queue. A cell that does not fit is marked yellow (**Short**). If
every process joins the queue, the state is safe.

The `requests` table lists the requests in order. Each is checked three ways: no more than
the process's remaining `need` (otherwise it is an error), no more than `available` (otherwise
the process waits), and safe if granted. For the last, the request is granted
provisionally, the safety check runs, and an unsafe result rolls it back. Granted requests
turn pink and refused ones grey.

## Why it works

The safety check is greedy, and that is enough: once a process can finish, letting it finish
only adds to `work`, so it never hurts to pick it now. If some order lets every process
finish, the greedy scan finds one. A safe state cannot deadlock, because even if every
process asks for its full maximum at once, the system can satisfy them one at a time in the
safe order. An unsafe state is not yet a deadlock, but the system can no longer guarantee
avoiding one, so the banker refuses to enter it.

- **textbook**: the five processes and three resources from Silberschatz. The starting state
  is safe, with order P1, P3, P4, P0, P2. P1 asks for (1, 0, 2): still safe, granted. P4 asks
  for (3, 3, 0), but only (2, 3, 0) is free, so P4 must wait. P0 asks for (0, 2, 0), which is
  available, but granting it leaves (2, 1, 0) free and no process whose need fits: the scan
  marks every row short, and the request is rolled back.
- **one-resource**: one resource with 3 units free; the safe order is P1, P2, P0. Granting P0
  even one unit leaves 2: P1 can finish, which brings the free units to 4, but then P0 and
  P2 each need 5. One unit
  makes the difference. P1's request for 2 is granted, since it lets P1 finish at once. P2
  asks for 6 while its remaining need is 5: an error.
- **reverse-order**: the safe order is P3, P2, P1, P0, the reverse of the process order, so
  the scan passes over the earlier rows several times before they fit. P0's request for one
  unit of A would leave P3 one short, and nothing else fits, so it is refused. P3's request
  for (1, 1) uses everything that is free, yet it is safe: it completes P3's claim, P3
  finishes and returns all of it.

## Cost

With n processes and m resource types, comparing a need row with `work` costs O(m). Each
pass over the processes finds at least one that can finish or ends the check, so there are at
most n passes of n rows: O(n² · m) per safety check, and one check per request. The tables
take O(n · m) space.

## Pitfalls

- **The maximum must be known in advance.** Real programs rarely know their maximum claim,
  and declaring a generous one makes the banker refuse requests that would be fine.
- **Unsafe is not deadlocked.** An unsafe state may still work out if processes ask for less
  than their maximum. The banker is conservative: it refuses some requests that would not
  have led to deadlock.
- **Roll back completely.** A provisional grant changes `available`, `allocation` and `need`;
  forgetting to undo any of them corrupts every later decision.
- **Check the claim first.** A request beyond the declared need is a bug in the process, not
  something to wait for: waiting would never help.
- **The process set must be fixed.** New processes arriving or old ones changing their
  claims require re-running the check from scratch.

## In practice

General-purpose operating systems do not use the banker's algorithm: the cost of a check on
every request, and the need for known maximum claims, are too high. They ignore deadlock,
prevent it by ordering locks, or detect it after the fact (see deadlock detection). The idea
survives where claims are known: admission control in real-time and batch systems, resource
reservation in cluster schedulers, and databases that require transactions to declare their
locks up front.
