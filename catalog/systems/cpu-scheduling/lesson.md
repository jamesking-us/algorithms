## The idea

A CPU runs one job at a time. When several jobs are ready, the **scheduler** decides which
runs next, and that choice alone decides how long each job waits. Each job here has an
**arrival** time and a **burst**: the units of CPU time it needs. Three classic policies
are run on the same jobs, one after the other:

- **First come, first served (FCFS):** run jobs in the order they arrived, each to the end.
- **Shortest job first (SJF):** when the CPU is free, run the waiting job with the shortest
  burst, to the end.
- **Shortest remaining time first (SRTF):** the preemptive form of SJF. Whenever a job
  arrives, compare it with the running job; if it needs strictly less time than the running
  job has left, the running job goes back to the queue and the newcomer takes the CPU.

The **ready queue** (in the tray) is a priority queue in all three cases. Only its key
changes: the arrival time for FCFS, the burst for SJF, the time left for SRTF. Each chip
reads `job · key`.

The **gantt** table is the Gantt chart: one row per policy, one column per unit of time,
and in each cell the number of the job that held the CPU. Blue cells are time used; the
green cell is the unit in which a job finished. When a job finishes, its **waiting time**
(time spent ready but not running) and its **turnaround time** (from arrival to completion)
go into the two tables, one column per policy. Turnaround is waiting time plus burst.

## Why it works

All three policies keep the CPU busy whenever a job is ready, so they finish the last job at
the same moment, and the Gantt rows have the same length. What differs is the order, and
order is everything for waiting time: every unit a long job runs early is a unit that every
job behind it waits.

That is why SJF is optimal for total waiting time when all jobs are present at the start.
Swap any two adjacent jobs that are out of order, long before short, and the short one waits
the long one's burst less while the long one waits the short one's burst more: the total
drops. A schedule with no such pair is shortest first. SRTF extends the argument to jobs
that arrive over time: at every moment it works on the job that can be finished soonest, and
no schedule, preemptive or not, has a smaller total waiting time. The averages at the end of
each run (`FCFS average wait` and so on) show it on every input.

**The convoy effect** is the case FCFS gets wrong. P1 needs 10 units and arrives first; three
short jobs arrive just after and wait behind it, like cars behind a lorry. FCFS averages 7.25
units of waiting. SJF barely helps (7.00), because P1 has already started when the others
arrive and SJF never interrupts. SRTF preempts P1 at time 1, clears the three short jobs by
time 7, and averages 2.00.

In **Five jobs arriving over time**, SJF beats FCFS by running P5 (2 units) before P3 and
P4, and SRTF does better still by preempting P2 when P3 arrives at time 4 with less to do.
Some job pays for every gain: P2 waits 7 units under SRTF against 1 under FCFS.

## Cost

Run as here, one time unit at a time, a policy costs O(T · n) for T units of time and n jobs,
because each step checks which jobs arrive. A real scheduler is driven by events (arrivals
and completions) instead of clock ticks and keeps the ready queue in a binary heap: O(log n)
per event, O(n log n) in all, and O(n) space.

## Pitfalls

- **SJF needs the future.** The burst of a job is not known when it arrives. Schedulers
  estimate it from the job's past bursts, typically with an exponential average
  `estimate = a · last burst + (1 − a) · previous estimate`.
- **Starvation.** Under SJF and SRTF a long job can wait forever if short jobs keep
  arriving. Aging, raising a job's priority the longer it waits, is the usual remedy.
- **Ties.** In **Ties in arrival, length and time left**, P2 and P3 arrive together needing 2
  units each, and the smaller job number goes first. At time 3, P4 arrives needing 1 unit
  while P3 has 1 unit left: SRTF preempts only for strictly less work, so P3 keeps the CPU.
  Preempting on a tie would add a context switch and gain nothing.
- **Idle time is not waiting.** In the same input the CPU is idle at times 9 and 10 because
  P5 has not arrived; those empty columns count against no one.
- **Mixing up the measures.** Waiting time, turnaround time and response time (until a job
  first runs) rank policies differently. Say which one is being minimised.

## In practice

Batch systems that know or are told how long jobs take use shortest-first ideas: cluster
schedulers ask for a time limit with each job and use it to fill gaps. Interactive operating
systems do not know burst lengths and care about response time, so they use round robin and
its descendants, such as the multilevel feedback queue, or proportional-share schedulers
like Linux's CFS and its successor EEVDF. Shortest remaining time first survives wherever
sizes are known in advance, for example in scheduling requests for files of known size.
