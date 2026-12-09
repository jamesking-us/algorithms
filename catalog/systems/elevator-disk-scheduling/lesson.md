## The idea

A hard disk reads data with a head on an arm that moves across the platter's **cylinders**,
numbered here 0 to 199. Moving the arm (a **seek**) takes milliseconds, far longer than the
transfer itself, so when several requests are waiting, the order in which they are served
decides how much time goes into seeking. Four policies serve the same queue:

- **FCFS** (first come, first served) serves the requests in the order they came.
- **SSTF** (shortest seek time first) always serves the waiting request nearest the head.
- **SCAN**, the **elevator** algorithm, keeps moving in one direction, serving every request
  it passes, runs on to the edge of the disk and turns round.
- **C-SCAN** (circular SCAN) serves in one direction only: at the edge it returns to the
  other edge without serving, and sweeps the same way again.

The `requests` bars are the waiting cylinders, in arrival order; each turns green when it is
served, and resets before the next policy. The `head` chart plots where the head is (up the
side) against the total distance it has travelled so far (along the bottom), one line per
policy, so a longer line is more seeking. Steep zigzags are wasted travel. The `seek`
variables give each policy's total, and the captions explain each policy as it starts and
each turn at an edge.

## Why it works

FCFS ignores where the head is, so it zigzags across the disk. SSTF is greedy: each step is
as short as possible, which keeps the total low but does not make it the least possible. SCAN
and C-SCAN pass over each region of the disk at most once or twice per sweep, so their total
is bounded by about two or three disk widths however the requests are arranged.

- **textbook**: head at 53, moving down, the queue from the operating systems textbooks.
  FCFS travels 640 cylinders; SSTF 236; SCAN goes down to 0 first and then up to 183, also
  236; C-SCAN goes down to 0, jumps to 199 and sweeps down to 65, 386, of which the jump is
  199.
- **sweeping-up**: the same queue with the head moving up. SCAN must first run up to 199 and
  back down to 14, so it travels 331; C-SCAN 382. Direction matters: SCAN was a perfect
  choice when the head happened to be moving towards the near end.
- **greedy-trap**: head at 100 with requests clustered around it and two outliers at 12 and
  190. SSTF zigzags outwards through the cluster (watch its line wander back and forth near
  100), reaches 12 on the far left, and only then crosses the whole disk to 190: 318. SCAN
  goes straight up through 104 to 190, then to the edge and back down: 286. Being greedy at
  every step led SSTF into a long final trip.

## Cost

With n waiting requests, FCFS takes O(1) per request. SSTF and SCAN as written here scan the
queue for the nearest request in the right direction, O(n) per request and O(n²) in all. With
the queue kept sorted by cylinder (a balanced tree), SSTF and SCAN find the next request in
O(log n). The distance travelled is the measure that matters; for SCAN it is at most twice
the disk width, and for C-SCAN at most three times (counting the return).

## Pitfalls

- **Starvation under SSTF.** A stream of new requests near the head can keep a far request
  waiting indefinitely. SCAN and C-SCAN serve every request within one or two sweeps.
- **Running to the edge is wasted.** SCAN and C-SCAN here go to cylinder 0 or 199 even with
  no request there. **LOOK** and **C-LOOK** turn at the last request instead; on
  **greedy-trap**, LOOK would save the 18 cylinders from 190 to 199 and back.
- **Unfair middles.** SCAN passes the middle cylinders twice per round trip and the edges
  once, so requests near the edges wait longer on average. C-SCAN gives every cylinder the
  same wait, at the cost of the return trip.
- **Counting the return.** Some books do not count C-SCAN's jump back as seek distance; the
  arm still has to travel it. This code counts it.
- **Seek distance is not seek time.** A seek of 100 cylinders takes far less than 100 seeks
  of 1, because the arm accelerates and every seek has a fixed settling time. The rotational
  delay before the data passes under the head is ignored here entirely.

## In practice

Disk controllers and drive firmware reorder requests themselves (native command queuing),
taking rotation into account as well as seeks. Linux's I/O schedulers (`mq-deadline`, `bfq`,
`kyber`) sort and merge requests, with deadlines to stop starvation. On SSDs there is no head
to move, so seek order hardly matters and Linux often uses `none`. The elevator idea lives
on wherever a single moving resource serves requests along a line: real elevators, tape
drives and robotic storage arms.
