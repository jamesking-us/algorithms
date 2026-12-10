## The idea

Many distributed systems need one process to act as **coordinator**: to hand out work, order
updates or hold a lock table. When it fails, the others must agree on a replacement. The **bully
algorithm** (Garcia-Molina, 1982) gives every process a distinct id and makes the live process with
the **highest id** the coordinator. It uses three messages:

- **election**: sent by a process that has found the coordinator gone, to every process with a
  higher id.
- **answer**: the reply of a live higher process. It means "I outrank you, stand aside", and the
  answering process starts an election of its own.
- **coordinator**: sent by the winner to every process with a lower id.

A process that sends election messages and receives no answer within its **timeout** knows that no
higher process is alive, so it wins. A process that does get an answer waits for the coordinator
message; if none comes in time, the higher process must have failed meanwhile, and it starts again.

In the **processes** graph, P1 to P6 have ids 1 to 6, and the number beside each is the id of the
coordinator it believes in. A process holding an election is **Electing**, one that has been
answered and is waiting is **Outranked**, the winner is **Coordinator**, and a crashed process is
**Down**. The label on a link is a message on its way; elections go up, answers and announcements go
down. A flash on a link is a message arriving.

## Why it works

Every election message goes to all higher processes, and every live receiver answers and starts its
own election, so elections climb until they reach the highest live process. Nothing outranks it, so
no answer comes back, and it announces itself to everyone below. Any lower process that was electing
gets an answer from some higher process and steps aside. The timeouts make this safe: with messages
taking at most `delay` ticks, an answer arrives within a round trip, which the timeout covers.

- **The coordinator P6 crashes**: P2 notices and sends election messages to P3 to P6. P3, P4 and P5
  answer and hold their own elections; P6 is down and never answers. P5 hears nothing back from P6
  within 3 ticks and announces itself to P1 to P4.
- **P1 and P3 notice at almost the same time**: two elections start, with messages taking up to 2
  ticks. They overlap and merge: every process above P3 is reached by both, but each starts only one
  election, and P5 wins once.
- **P5 answers and then crashes before announcing**: P2, P3 and P4 have all been answered and are
  waiting. No coordinator message comes, so each times out and starts again, and this time P4 hears
  no answer and wins. The second timeout is what makes the algorithm survive a failure during the
  election itself.
- **P6 comes back after P5 has won**: a restarted process always holds an election. P6 has no one
  above it, so after its timeout it announces itself, and P5 steps down. This takeover, which the
  highest process forces whenever it returns, gives the algorithm its name.

## Cost

When the lowest process notices the failure, every process starts an election and sends to all
above it, so an election costs O(n^2) messages for n processes. When the highest live process
notices, it sends n - 1 election messages, gets no answer and sends n - 1 announcements. The time to
elect is a few timeouts, each at least a round trip.

## Pitfalls

- **Timeouts shorter than a round trip.** If an answer can arrive after the timeout, a process can
  declare itself coordinator while a higher one is alive: two coordinators. The bully algorithm
  assumes a synchronous system, with known bounds on message delay and processing time.
- **Network partitions.** On each side of a partition the highest live process wins, so there are
  two coordinators until the partition heals. Majority-based algorithms such as Raft avoid this.
- **Never giving up the waiting.** A process that has been answered must still time out if no
  coordinator message comes; otherwise the crash of the higher process leaves it waiting forever.
- **Churn.** Each time a high-id process restarts, it takes over again, even if the current
  coordinator works well.

## In practice

The bully algorithm is a textbook classic and appears in simple clustered systems that trust a local
network's timing, for example to choose a master among a few replicas. Systems that must survive
partitions and arbitrary delays instead use leases and consensus: Raft and ZAB (ZooKeeper) elect a
leader by majority vote, and the highest-id rule survives only as a tie-breaker. Ring-based election
(Chang and Roberts) is a cheaper alternative with O(n log n) messages on average.
