## The idea

Round robin shares the CPU in turns. Ready jobs wait in a first-in, first-out **ready
queue** (in the tray). The scheduler takes the job at the front and lets it run for at most
one **quantum** of q time units. If the job finishes, it leaves; if not, a timer interrupt
takes the CPU back and the job goes to the back of the queue. Every job gets a turn before
any job gets a second one.

The **gantt** table has one row per job and one column per unit of time. When a job runs,
its cell shows how much work it has left afterwards, so each row counts down to 0; the green
cell is where the job finishes. Reading down a column shows which job had the CPU then.

Switching from one job to another is a **context switch**: the kernel saves the registers
of one job and loads those of the next. The `context switches` counter rises each time the
job taken from the queue differs from the one that ran last. A job that is given the CPU
again because nothing else is ready costs no switch.

## Why it works

Round robin bounds how long any ready job can wait for its next turn: with n jobs in the
queue it is at most (n − 1) · q. No job can starve, and short interactive jobs get the CPU
soon after they become ready, which is what a user at a keyboard notices. The price is paid
in turnaround time and in switches.

The three inputs run the same four jobs with three quanta:

- **Quantum 1** interleaves everything. Short jobs start almost at once, but they also
  finish late, because each turn is followed by everyone else's: P2 needs 3 units and is not
  done until time 9. There are 13 context switches, and the average turnaround is 11.
- **Quantum 3** lets P2 (3 units) and P4 (2 units) finish within a single turn. Only P1 and
  P3 need a second turn. Five switches, average turnaround 10.5.
- **Quantum 8** is at least as long as every burst, so no job is ever cut off and round
  robin becomes first come, first served: three switches, average turnaround 10.25. Here
  it even wins on turnaround, but only because no job is very long; a 100-unit job at the
  front would make everyone wait for it, the convoy effect of FCFS.

One rule decides the order when a quantum expires at the same moment a job arrives. Here the
newcomer joins the queue first and the preempted job after it: in **Quantum 3**, P4 arrives
at time 3 just as P1's first turn ends, and P4 is ahead of P1 in the queue.

## Cost

Each time unit costs O(1) for the running job plus the check for arrivals, and each
dispatch O(1) on the queue: O(T + n) for T units and n jobs when arrivals are handled as
events (the code here scans the jobs at every unit, O(T · n), to stay short). The queue
holds at most n jobs. The real cost is outside the algorithm: each context switch takes
time, typically microseconds, and disturbs the caches, so the useful fraction of the CPU is
about q / (q + switch time).

## Pitfalls

- **A quantum that is too small** spends the CPU on switching. **A quantum that is too
  large** turns round robin into FCFS, with its poor response time. A common rule of thumb
  is that most bursts, around 80 percent, should fit in one quantum.
- **Where the preempted job goes.** It goes to the back, behind jobs that arrived during its
  turn. Putting it at the front, or ahead of newcomers, quietly favours the running job.
- **Counting switches.** A job that runs two quanta in a row because the queue is empty has
  not been switched out. The counter here only rises when the job changes.
- **Round robin is fair in turns, not in outcome.** It ignores how long jobs are, so its
  average turnaround is usually worse than shortest job first.

## In practice

Time slicing in every general-purpose operating system descends from round robin. Linux's
schedulers and Windows both preempt a thread when its time slice ends, though the slice
length and the choice of the next thread depend on priorities, and a thread that blocks for
I/O gives up the rest of its slice. Round robin also appears in networking, where routers
serve queues in turn so that no flow can monopolise a link, and in load balancers that hand
requests to servers in rotation.
