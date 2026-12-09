## The idea

A list of jobs, each taking one unit of time, each with a deadline and a profit. The profit is
earned only if the job is done by its deadline. One job can run at a time, in slots 1, 2, 3
and so on. Choose which jobs to do, and when, to earn the most.

A greedy rule solves it. Take the jobs from the most profitable down. Put each in the
**latest** free slot no later than its deadline. If every slot up to its deadline is taken,
skip the job.

The `jobs` table lists the jobs from the most profitable down; the letters show the order in
which they were given. The `slots` table has one cell per time slot, up to the latest deadline,
and shows the profit of the job done there. For each job the search reads slots from its
deadline backwards until it finds an empty one. A job that gets a slot turns orange and its
slot is written in the table; a job that finds none turns grey.

In **Five jobs, three slots**, A (profit 100, due by 2) takes slot 2 and C (27, due by 2)
takes slot 1. D and B are due by 1, and slot 1 is gone. E (due by 3) takes slot 3. The profit
is 142.

## Why it works

Two separate things have to be right: which jobs are chosen, and where they are put.

**Where.** Putting a job as late as possible keeps the early slots open for jobs that are due
sooner. **Why the latest free slot** shows the difference: A is due by 3 and goes to slot 3,
so B (due by 1) and C (due by 2) still fit, and all three are done. Had A taken slot 1, B could
not be done at all. Only D (due by 2) is left out, and rightly: slots 1 and 2 already hold two
jobs due by 2 that are each worth more. In fact, with this placement a job finds no free slot only when no
schedule at all could do it together with the jobs already chosen. Take the longest run of
full slots 1 to `t` that covers the job's deadline. Every job in it is due by `t`, or it would
have gone after `t` when it was placed. So `t + 1` jobs would all be due by `t`, and there are
only `t` slots for them.

**Which.** The sets of jobs that can all be done on time form what is called a matroid: any
part of such a set can be done too, and a smaller set can always be grown by some job of a
larger one. For any matroid, taking items from the most valuable down and keeping each one that
still fits gives the most valuable set. Informally, if a best schedule left out the most
profitable job that fits, that job could replace a less profitable one in it.

## Cost

Sorting takes `O(n log n)`. The search for a slot can read back over up to `d` slots, where `d`
is the latest deadline, so the whole is `O(n log n + n·d)` time in the worst case, and
`O(n + d)` space.

The search can be made almost constant time with a disjoint-set forest over the slots. Each
slot points to the latest free slot at or before it; when a slot fills, it is joined to the
slot before it. A find with path compression then jumps over every run of full slots at once.

## Pitfalls

- **Earliest free slot.** It looks natural and is wrong, as **Why the latest free slot**
  shows.
- **Taking jobs in deadline order.** Doing the most urgent jobs first maximises how many are
  on time, not the profit. In **Everything due by time 2**, three jobs due by 1 compete for one
  slot, and only the most profitable of them, D, should get it.
- **Slots beyond the number of jobs.** Only the first `min(n, d)` slots can ever be used.
  With large deadlines, cap the table at `n` slots.
- **Unit length.** Everything here depends on every job taking one slot. With different
  lengths the problem is NP-hard; it contains the knapsack problem.

## In practice

The rule schedules short tasks with due dates and rewards: batch jobs before a cut-off,
deliveries before a promised time, adverts before an event. It is also the textbook example of
a greedy algorithm justified by matroid theory, the same theory that explains why Kruskal's
algorithm finds a minimum spanning tree.
