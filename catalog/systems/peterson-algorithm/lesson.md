## The idea

Two threads share some data, and each has a **critical section**, the code that uses it. At most
one thread may be inside at a time: **mutual exclusion**. Peterson's algorithm (1981) achieves it
for two threads using nothing but ordinary reads and writes of three shared variables, the rows
of the `shared` table:

- `flag[0]` and `flag[1]`: thread i sets `flag[i]` to 1 when it wants to enter;
- `turn`: which thread must wait if both want to enter.

Each thread runs the loop shown in its row of the `program` table, where its next step is marked
**Next step**:

1. `flag[me] = 1`: announce that it wants to enter;
2. `turn = other`: politely give the turn away;
3. `while flag[other]` `and turn == other`: wait while the other thread wants in *and* it is the
   other's turn;
4. the **critical section** (marked **In critical section**);
5. `flag[me] = 0`: leave.

Each step is a single read or write of shared memory. A schedule decides which thread takes the
next step: a scripted prefix of 0s and 1s, then a seeded random choice, as a real machine might
interleave the threads in any order. The `running` variable names the thread that is moving, and
the `critical section` chart plots how many threads are inside; it must never go above 1. When a
thread has done all its rounds its row is marked **Finished**, and at the end `most inside at
once` sums up the run.

## Why it works

Suppose both threads are inside. Each passed its waiting loop, so each saw either the other's
flag down or the turn set to itself. Both flags were up from before either thread wrote `turn`,
so consider the thread that wrote `turn` **last**, say T1, which wrote `turn = 0`. When T1 then
checked, T0's flag was up (T0 had raised it before writing `turn` earlier) and `turn` was still 0,
the other's: T1 must have been waiting. A contradiction, so at most one thread is ever inside.
The same reasoning shows a thread never waits forever: if T0 waits, T1 is inside or about to be,
and when T1 comes round again it sets `turn = 0` and lets T0 through. So T0 waits for at most one
turn of T1: **bounded waiting**.

- **both-want-in**: the threads alternate step by step. Both raise their flags, T0 gives the turn
  to T1, then T1 gives it to T0. T0 checks: T1's flag is up but the turn is T0's, so T0 enters.
  T1, which wrote `turn` last, waits until T0 lowers its flag. The chart never passes 1.
- **one-at-a-time**: T0 runs six steps alone. T1's flag is down, so T0 walks straight in without
  looking at the turn. Contention costs nothing when there is none.
- **turn-before-flag**: the same code with the first two lines swapped. T0 gives the turn away,
  then T1 runs: it gives the turn to T0, raises its flag, sees T0's flag still down and enters.
  Now T0 raises its flag, sees T1's flag up but the turn is T0's, and enters too. The chart reaches
  2 and the caption reports that mutual exclusion is broken. The argument above needs the flag to
  be raised *before* the turn is given.
- **flags-only**: no `turn` at all, just "wait while the other's flag is up". Exclusion holds,
  but once both threads raise their flags together, each waits for the other's to fall, for ever;
  the caption reports it. The turn variable exists to break that tie.

## Cost

Entering costs a constant number of reads and writes when there is no contention. Under
contention the waiting thread spins, reading the shared variables over and over, which burns its
processor's time and memory bandwidth, but it waits for at most one critical section of the other
thread. The space is three shared variables. The algorithm works for exactly two threads;
generalisations to n threads (the filter lock, or a tournament tree of two-thread locks) cost
O(n) or O(log n) steps to enter.

## Pitfalls

- **Order of the first two lines.** Giving the turn before raising the flag breaks the algorithm,
  as **turn-before-flag** shows.
- **Real hardware reorders memory.** The proof assumes every write is seen by the other thread in
  program order (sequential consistency). Modern CPUs buffer writes, so on x86 a thread can read
  the other's flag before its own write is visible, and both enter. A real implementation needs a
  memory fence or sequentially consistent atomics.
- **Compilers can hoist the loop.** If the flags are not volatile or atomic, the compiler may read
  them once and spin for ever on a stale copy.
- **Spinning is wasteful.** A practical lock spins briefly, then asks the operating system to put
  the thread to sleep.

## In practice

Peterson's algorithm is mostly a teaching tool and a classic subject for model checkers, which
can explore every interleaving of the steps on screen and confirm the proof. Real locks are built
on atomic instructions such as compare-and-swap or test-and-set, which make the problem easier
and work for any number of threads. The ideas survive, though: announcing intent and then
deferring is how many lock-free protocols break ties, and the memory-ordering pitfall is the
reason languages such as C++ and Java define memory models with explicit fences.
