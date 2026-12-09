## The idea

Threads that share data need **mutual exclusion**: at most one of them may be in its
**critical section**, the code that touches the shared data, at any time. Hardware provides
atomic instructions such as compare-and-swap for this, but Lamport's **bakery algorithm**
(1974) needs nothing more than ordinary reads and writes of shared variables. It works like
the ticket machine at a bakery counter: on arrival a customer takes a number one larger than
any number already handed out, and customers are served in number order.

Each thread i owns two shared variables, the rows of the `shared` table: `choosing`, set
while it is picking a number, and `number`, its ticket (0 means it is not waiting). To enter,
a thread

1. sets `choosing` to 1, reads every other thread's `number`, takes one more than the largest
   it saw, and sets `choosing` back to 0 (the **doorway**: its row is marked **Choosing**);
2. then, for each other thread j in turn, waits while j is choosing, and then waits while j
   holds a ticket that comes before its own (its row is marked **Waiting**). Ticket
   (number, thread) comes before another if its number is smaller, or the numbers are equal
   and its thread index is smaller;
3. enters the critical section (**In critical section**), and on leaving sets its
   `number` back to 0.

A seeded scheduler runs one small step of one thread at a time, in an unpredictable order,
as a real machine might interleave them. The `running` variable names the thread that is
running, and the `critical section` chart plots how many threads are inside it after each
step; it must never go above 1. A thread that has finished all its rounds is marked
**Finished**.

## Why it works

Suppose thread i is inside, so it has passed both waits for thread j. When i read j's
`number`, j was not in the doorway: i had just waited for j's `choosing` to be 0. So there
are two cases. If j's number was 0, j had not yet entered the doorway, and when it does, it
will read i's ticket, already written, and take a larger one; then j must wait for i. If j's
number was not 0, it was j's final ticket, and it came after i's ticket, or i would still be
waiting; then j, checking i, waits too. Either way i and j are never inside together. Nobody
waits forever either: tickets are served in order, and a thread that leaves and comes back
takes a ticket after everyone already waiting.

Two threads that read the same numbers at the same time take the **same** number. The thread
index breaks the tie, so the order is still total.

- **three-threads**: three threads each enter twice. T1 and T2 pick their tickets
  concurrently and both take 4: the caption flags the tie, and T1, the lower thread, goes
  first. The chart shows short spikes to 1 and never higher.
- **four-threads**: four threads, one entry each, with two ties: T1 and T2 both take 1, and
  T3 takes 2, the same as T0. Each tie goes to the lower thread.
- **without-choosing**: the same algorithm with the `choosing` flag removed. T0 reads T1's
  number, 0, and is suspended before it writes its own. T1 then reads T0's number, still 0,
  takes 1, finds no thread ahead of it, and enters. T0 resumes, writes 1 (from its stale
  read), sees T1's 1 and, as the lower thread, wins the tie and enters as well. The chart
  reaches 2 and the caption reports that mutual exclusion is broken. The flag exists exactly
  to make T1 wait until T0's number is written.

## Cost

Taking a number reads all n numbers, O(n). Waiting checks each of the n − 1 other threads
once, but each check may have to spin while that thread goes first, so the wait itself is not
bounded by any number of steps: it depends on how long the others stay inside. The shared
state is two variables per thread, O(n) space, and every thread reads all of them, so the
memory traffic grows with the number of threads even when only one wants to enter.

## Pitfalls

- **Tickets grow without bound.** As long as some thread always holds a ticket, the numbers
  keep rising; in a real implementation they could overflow. Variants bound them, at extra
  cost.
- **Do not drop `choosing`.** As **without-choosing** shows, reading a number while its
  owner is mid-way through computing it is enough to break exclusion.
- **Real hardware reorders memory.** The proof assumes sequentially consistent memory. On
  modern CPUs and compilers, plain loads and stores can be reordered, so a real
  implementation needs memory fences or atomic variables with sequentially consistent
  ordering.
- **Spinning wastes time.** A waiting thread busy-waits, using its CPU. Practical locks spin
  briefly and then sleep until woken by the operating system.

## In practice

The bakery algorithm is rarely used as a lock: hardware atomic instructions give simpler and
faster locks, such as ticket locks (a bakery with an atomic counter handing out the numbers)
and queue locks like MCS, used in the Linux kernel. Its lasting value is in the ideas: that
mutual exclusion can be built from reads and writes alone, even of registers that may return
garbage while being written, and that a first-come, first-served order of tickets gives
fairness. Ticket ordering appears in distributed systems too, as Lamport's logical clocks.
