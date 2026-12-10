## The idea

Many shared data structures are read far more often than they are written: a cache, a routing
table, a configuration. Readers do not disturb one another, so letting them in together is safe
and much faster than letting them in one at a time. A writer, though, must have the data to
itself. A **readers-writers lock** enforces exactly this: any number of readers **or** one
writer.

The interesting question is what happens when both are waiting. The `lock` table shows the lock's
state: how many threads are `reading`, whether one is `writing`, and how many readers and writers
are waiting in line. Threads follow a script: each arrives at a given tick and, once let in,
holds the lock for a given number of ticks. The `timeline` table has a row per thread and a
column per tick (the `tick` variable shows the current one); each cell shows what the thread was
doing: **Waiting**, **Reading** or **Writing**. At every tick, threads whose time is up release
the lock, new arrivals join the line, and then the **policy** decides who goes in:

- **reader preference**: a reader may enter whenever no writer is writing, even if writers are
  waiting; a writer enters only when the lock is completely free;
- **writer preference**: while any writer is waiting, no new reader may enter; the waiting writer
  goes in as soon as the current readers leave.

At the end the caption names any thread that waited and never got in.

## Why it works

Both policies keep the basic rule: a writer is admitted only when nobody holds the lock, and a
reader only when no writer holds it, so the timeline never shows a writer's cell in the same
column as anyone else's. They differ in **fairness**, and each fails in a mirror-image way.

- **reader-preference**: R1 starts reading at tick 0 and W1 arrives at tick 1. New readers keep
  arriving every two ticks and each reads for four, so their reading overlaps and the count of
  readers never drops to 0. Each newcomer goes straight in, because nobody is *writing*, and W1
  waits for ever: the caption reports it starved.
- **writer-preference**: the same script under writer preference. Once W1 is waiting, R2 and R3
  have to queue behind it. When R1 leaves at tick 4, W1 writes for two ticks, and then the
  waiting readers go in together, sharing the lock. Everyone gets in.
- **writers-starve-readers**: writer preference, now with a stream of writers that overlap the
  same way: W2 arrives before W1 finishes, W3 before W2 finishes, and so on. A writer is always
  waiting, so R1, who arrived at tick 1, is never let in.

Neither policy is fair under a steady load of the favoured kind. Fair locks queue everyone in
arrival order and let a batch of consecutive readers in together; others alternate between the
two groups.

## Cost

Each operation on the lock is O(1): it changes a couple of counters and perhaps wakes waiting
threads. The real cost is in concurrency and contention. With reader preference, reads never
wait for queued writers, which maximises read throughput but can delay a write indefinitely.
With writer preference, a single waiting writer stalls every newly arriving reader, which keeps
data fresh but lowers read throughput. In a real implementation the counters themselves are
shared memory written by every reader, so on many cores the lock's cache line bounces between
processors, which can make a readers-writers lock slower than a plain mutex for short reads.

## Pitfalls

- **Starvation is the default.** A naive implementation of either policy starves someone under a
  steady load, as **reader-preference** and **writers-starve-readers** show. Choose the policy
  deliberately.
- **Upgrading a read lock deadlocks.** Two readers that both try to become writers each wait for
  the other to stop reading. Most libraries forbid upgrading, or allow only one upgradable reader.
- **Recursive read locks can deadlock under writer preference.** A thread holding a read lock
  that asks for it again waits behind a queued writer, who waits for the first read lock.
- **Short critical sections may not benefit.** If reads are brief, the bookkeeping costs more than
  the parallelism gains.

## In practice

Readers-writers locks are everywhere: `pthread_rwlock_t` in POSIX (glibc lets the caller choose
reader or writer preference), `ReentrantReadWriteLock` in Java (with an optional fair mode),
`std::shared_mutex` in C++ and `RWLock` in Rust. The Linux kernel goes further for read-mostly
data: **seqlocks** let readers run without writing shared memory at all and retry if a write
overlapped, and **RCU** (read-copy-update) lets readers run with no locking while writers publish
new versions. Databases use shared and exclusive locks on rows and tables, the same idea at a
larger scale.
