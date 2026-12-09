## The idea

One machine, and a list of jobs. Each job has a start time, a finish time and a value. Choose
jobs so that no two overlap and their total value is as large as possible.

When every job is worth the same, this is activity selection, and the greedy rule "take the
job that finishes first" solves it. With values the rule fails, and so does every other simple
rule. Dynamic programming solves it.

Sort the jobs by finish time; that is the order of the rows of the table and of the bars in
the timeline, top to bottom. For each job `j` work out `p(j)`, the last row whose job is over
by the time job `j` starts. The jobs in rows 1 to `p(j)` are exactly the ones that can come
before job `j`. Then fill in the `best` column from the top:

`best[j] = max(value[j] + best[p(j)], best[j − 1])`

Either the best schedule of the first `j` jobs uses job `j`, and the rest of it is the best
schedule of rows 1 to `p(j)`, or it does not, and it is the best schedule of the first
`j − 1`. The row `none` holds 0, the value of no jobs at all.

On screen, the job being decided turns orange in the timeline, and a pink line marks its
start. `p(j)` is found by binary search in the `to` column: the jobs whose bars end left of
the pink line. The last cell of the `best` column is the answer. A walk back from the bottom
row then reads off the jobs: chosen rows turn orange, the others grey.

## Why it works

Take any best schedule of the first `j` jobs. Job `j` finishes last of them, so if the
schedule uses it, every other job in it finishes by the time job `j` starts, and so lies in
rows 1 to `p(j)`. Those jobs must themselves be a best schedule of rows 1 to `p(j)`: a
better one could replace them and beat the whole. If the schedule does not use job `j`, it is
a schedule of the first `j − 1` jobs, and again must be a best one. So the recurrence
considers every possibility, and `best[j]` is right as long as the rows above it are.

The `to` column is sorted, because the rows are in finish order. That is what makes binary
search for `p(j)` possible, and why the sort by finish time comes first.

**Where the most valuable job first does worse** shows the trap of greed by value. B is
worth 8, more than any other job, but it overlaps both A and C. A, C and D fit together and
are worth 12.

**One long job worth more than five short ones** shows the trap of greed by count. Activity
selection would take the five short jobs, worth 12 together. The single long job A is worth
13.

In **Every job worth the same: activity selection again**, every value is 1, so `best`
counts jobs. It finds four, the same as the greedy rule does on these eleven jobs.

## Cost

Sorting takes `O(n log n)`. Each of the `n` binary searches takes `O(log n)`, and each cell of
`best` takes constant time. The walk back visits each row at most once. In all,
**O(n log n)** time and **O(n)** space.

## Pitfalls

- **Forgetting to sort by finish time.** The recurrence needs every compatible earlier job to
  lie in one block of rows above. Sorted by start time, they do not.
- **Touching jobs.** Here a job may start at the moment another finishes, so the search asks
  for `to ≤ from`. If touching jobs conflict, it must ask for `to < from`.
- **`p(j)` by a linear scan.** Scanning back from row `j − 1` is correct but makes the whole
  algorithm `O(n²)`.
- **Ties.** In **Eight jobs with values** the last row can be reached two ways, D with H or B
  with G, both worth 11. This walk back prefers to take the job when taking it is no worse,
  so it chooses D and H.

## In practice

The same recurrence schedules jobs on a machine, bookings of a room or a vehicle, and
advertising slots, whenever each request has a value and requests conflict when they
overlap in time. It is also the standard first example of a dynamic program whose subproblems
are prefixes of a sorted list, where the hard part is seeing which earlier prefix each choice
leads to.

With several machines, or with jobs that may be moved in time, the problem becomes much
harder, and is usually solved with integer programming or heuristics.
