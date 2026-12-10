## The idea

Five philosophers sit at a round table, alternately thinking and eating. Between each pair of
neighbours lies one fork, and a philosopher needs **both** neighbouring forks to eat. Dijkstra
posed the problem in 1965 as an exercise in sharing resources between concurrent processes: the
philosophers are processes, the forks are locks, and each process needs two locks at once.

The `table` graph shows philosophers `P0` to `P4` on the outer circle and forks `F0` to `F4` on
the inner one. Fork `Fi` lies on `Pi`'s left and fork `F(i+1)` on its right. A philosopher who
wants to eat is **Hungry**. An edge marked **Reaching for** points at the fork the philosopher is
waiting for, one marked **Holding** is a fork in hand, and a philosopher with both forks is
**Eating**. Each philosopher shows how many meals they have eaten, and one who has eaten all
their meals is **Finished**.

A seeded scheduler plays the operating system: at each step it picks, at random, one philosopher
who can make progress, and that philosopher does one thing: becomes hungry, picks up a fork,
picks up the other, or finishes eating and puts both forks down. Three strategies are compared:

- **naive**: pick up the left fork, then the right one;
- **ordered**: pick up the lower-numbered of the two forks first;
- **waiter**: as naive, but a waiter lets at most four of the five sit down to try at once (the
  `seated` variable).

## Why it works

A **deadlock** needs four conditions at once (Coffman, 1971): each fork is held by one
philosopher at a time (mutual exclusion), a philosopher holds a fork while waiting for another
(hold and wait), nobody takes a fork from a neighbour (no preemption), and there is a **cycle** of
philosophers each waiting for a fork the next one holds (circular wait). The fixes break the
cycle.

With **ordered** forks, every philosopher grabs forks in increasing number. In a cycle of waiting,
each philosopher would hold a fork and wait for a higher-numbered one, and following the cycle
round the numbers would have to increase for ever, which is impossible. In practice P4, whose
forks are F4 and F0, reaches for F0 first, unlike everyone else, and that is enough.

With a **waiter**, at most four philosophers compete for five forks, so by the pigeonhole
principle at least one of them can get both forks, eat, and put them back; there is always
progress.

- **naive-deadlock**: left fork first. After four of the philosophers have eaten once, all five are
  hungry and each picks up their left fork. Now every fork is held and every philosopher
  waits for the fork on their right: the waiting edges turn **Waiting for ever** and the caption
  reports the deadlock. P0 never ate.
- **naive-lucky**: the same strategy with a different schedule. Everyone eats twice and no
  deadlock happens, but only because the scheduler never happened to let all five pick up their
  left fork in a row. A strategy that works on lucky schedules is still broken.
- **resource-ordering**: lower-numbered fork first. The scheduler starts from the same seed as
  **naive-deadlock**, yet everyone finishes: P4 reaches for F0, and if P0 holds it, P4 waits
  without holding anything, leaving F4 free for P3.
- **waiter**: left fork first again, but the `seated` variable never goes above 4. Whenever
  four are seated one of them can eat, and everyone finishes.

## Cost

The strategies cost almost nothing to run: ordering needs only a comparison of fork numbers, and
the waiter one counter (in a real system, a semaphore initialised to n − 1). What they cost is
**concurrency**. With five forks at most two philosophers can eat at once; ordering and the
waiter both allow that in principle, but each makes some philosophers wait who could have
eaten. And neither, by itself, guarantees **fairness**: a philosopher can in principle keep
losing the race for a fork. Making waiting fair needs queues on each fork.

## Pitfalls

- **Testing rarely finds deadlocks.** As **naive-lucky** shows, a deadlock-prone design can run
  correctly for a long time. Prevent the cycle by construction, or detect it at run time.
- **Lock ordering must be global.** Every thread must take locks in the same order; one thread
  that takes them in the opposite order reintroduces the cycle.
- **Releasing and retrying can livelock.** A philosopher who puts their fork back and tries again
  when the second one is busy avoids deadlock, but all five can keep picking up and putting down
  in step, making no progress.
- **Deadlock freedom is not starvation freedom.** A philosopher whose neighbours keep eating can
  wait indefinitely even though the table as a whole makes progress.

## In practice

The same patterns are standard practice for locks. Databases and operating systems order their
locks (the Linux kernel documents a lock order, and its `lockdep` tool checks it at run time),
and database transfers lock two accounts in a fixed order, such as by account number, for
exactly the reason **resource-ordering** shows. Limiting how many threads may compete, as the
waiter does, is a semaphore. Where ordering is impractical, database engines instead detect
cycles in a waits-for graph and abort one transaction, and the Chandy-Misra solution passes
"dirty" forks between neighbours to make the philosophers both deadlock-free and fair.
