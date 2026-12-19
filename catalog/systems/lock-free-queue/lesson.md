## The idea

A queue shared by several threads is usually guarded by a lock. A **lock-free** queue has none:
threads may be paused at any moment, and the others still get their work done. The tool is
**compare-and-swap** (CAS), one indivisible instruction: "if this memory cell still holds the value
I read, replace it with my new value; otherwise change nothing and tell me". A thread reads the
shared pointers into its own variables, works out the next state, and installs it with one CAS. If
another thread got in first, the CAS fails and the thread reads again.

The Michael-Scott queue is a linked list, the `queue` picture, with a `head` and a `tail` pointer.
The first node is a **dummy** (marked **Dummy node**, labelled D at the start): the first value is in
the node after it, so the list is never empty and enqueuers and dequeuers do not touch the same
pointer.

- **Enqueue** takes two CAS steps. Link the new node after the last one (`CAS next`: change that
  node's `next` from nil to the new node), then move `tail` to it (`CAS tail`).
- **Dequeue** takes one. Move `head` from the dummy to the node after it (`CAS head`); that node's
  value is the result and the node becomes the new dummy.

The `threads` table has a row per thread: the operation it is doing, the pointers it has read so
far, and the result of each CAS. The cell marked **Next step** is where the thread is. Each step is
one read or one CAS of shared memory, and a scripted schedule (the `running` variable) decides which
thread moves. The schedule is a stand-in for a real machine's unpredictable interleaving; the steps
are the real algorithm.

## Why it works

Between an enqueue's two steps the tail **lags**: the list has a new last node but `tail` still
points at the one before. Any thread can detect this (the node `tail` points at has a successor) and
any thread can repair it with the same CAS the enqueuer would have used. So no thread ever waits for
another: it **helps** and carries on.

- **two-enqueues**: both threads read the same tail (the node 20) and see nil after it. T0's
  `CAS next` links 30. T1's fails, marked **Failed compare-and-swap**: 20's `next` is no longer nil.
  T1 reads again and links 40 after 30. The queue ends as 10 20 30 40.
- **helping**: T0 links 20 and is then paused before moving the tail. T1 finds a node after the tail
  it read, moves the tail forward on T0's behalf, then enqueues 30. When T0 resumes, its `CAS tail`
  fails, harmlessly: the work is done.
- **nearly-empty**: the queue holds only the dummy. T1 starts a dequeue while T0 is half-way through
  an enqueue. T1 sees head and tail on the same node, yet a node after it: not empty, just lagging.
  It moves the tail, then takes 10. T2 later finds head and tail equal with nothing after: empty.

A failed CAS always means some other thread's CAS succeeded, so the system as a whole makes
progress even if one thread is unlucky for ever. That is the definition of lock-free.

The last two inputs switch to a lock-free **stack** whose popped nodes go to a free list and are
reused, to show the **ABA problem**. A pop reads `top` (node A) and A's `next` (node B), then does
"CAS top from A to B".

- **aba**: T0 reads A and B and is paused. T1 pops A, pops B, and pushes 40, which the allocator
  puts in the recycled node A. `top` is A again. T0's CAS compares pointers, sees A, and succeeds:
  it takes 40, which it never looked at, and sets `top` to B, which is **Free memory**. The value
  20, already handed to T1, is on the stack a second time, in a node the allocator may give out
  again at any moment. The caption reports the corruption.
- **aba-versioned**: every successful CAS also adds 1 to a `version`, and the CAS compares the pair.
  T0 read version 0; it is now 3; the CAS fails, T0 reads again, and the stack stays correct.

## Cost

Without contention an enqueue is two successful CAS steps and a dequeue one: O(1). With contention
a thread may retry, and there is no bound on one thread's retries (the algorithm is lock-free, not
wait-free), though every retry is caused by another thread finishing a step. CAS is cheap when
uncontended and expensive when many cores fight over one cache line, so at high contention a
lock-free queue is not automatically faster than a good lock. What it guarantees is that a thread
paused or killed at the wrong moment blocks nobody.

## Pitfalls

- **ABA.** Comparing a pointer says the address is the same, not that nothing happened. Reused
  memory makes this bite. Cures: a version counter beside the pointer, hazard pointers, epoch-based
  reclamation, or a garbage collector, which never reuses a node that some thread can still reach.
- **Freeing nodes.** The dequeuer on screen frees the old dummy at once. In a real program another
  thread may still hold that pointer; safe memory reclamation is the hardest part of the design.
- **Forgetting to help.** Without it, a thread paused between the two enqueue steps blocks every
  other enqueuer, and the queue is no longer lock-free.
- **Reading a consistent snapshot.** The published algorithm re-checks `tail` after reading its
  `next`; here each CAS catches the same staleness one step later.
- **Memory ordering.** The steps assume each read and CAS takes effect in order. Real code needs
  atomic types with the right ordering constraints.

## In practice

Maged Michael and Michael Scott published the queue in 1996. It is the algorithm behind
`ConcurrentLinkedQueue` in Java's standard library and many runtime work queues. The stack is
Treiber's, from 1986. Bounded ring buffers are often preferred where the capacity is known, and
many systems use a lock per end instead, which the same paper also describes.

Mutual exclusion built from plain reads and writes, without CAS, is the subject of
[Peterson's algorithm](../peterson-algorithm/); comparing the two shows how much one atomic
instruction buys.
