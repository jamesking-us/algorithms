## The idea

A key-value store that must survive crashed machines keeps every key on **N replicas**. The
replicas sit on a ring of nodes, and the key belongs to the first N nodes clockwise from its
position: here A, B and C out of the five nodes A to E. There is no leader. A client sends a
write to all N and calls it done once **W** of them have acknowledged it; it sends a read to
all N and answers once **R** of them have replied, keeping the reply with the highest version.

The rule that makes this work is **R + W > N**. Any set of W replicas and any set of R
replicas then share at least one node, so every read quorum contains a replica that took the
latest acknowledged write.

The `ring` graph shows the five nodes and the client. Each operation draws its messages as
labelled edges: `put #2` and `ack` for a write, `get` and `#2 = 7` for a read. The
`replicas` table holds each node's version, value and, for a stand-in, the node the copy is
really for. Nodes are marked **Up to date** when they hold the newest acknowledged
version, **Stale** when they hold an older one, **Holds a hint** for a stand-in, and **Down**.
Which replies arrive, and in which order, is given in the input: that is where a real
network's delays and losses would come in.

The quorum arithmetic, read repair and hinted handoff are real mechanisms. The network is a
script, and the versions are simple counters from the one client that writes, a stand-in for
the vector clocks or timestamps a store with many writers needs.

## Why it works

- **overlapping-quorums**: N = 3, R = 2, W = 2. The first write reaches A and B but not C.
  The read then hears from C first and A second. C's copy is old, but A's has version 2, so
  the read returns 7. Every pair of two replicas out of three overlaps, so this always
  happens. After answering, the reader sends version 2 to C: that is **read repair**. The
  second round repeats the story with A as the replica that missed the write.
- **stale-read**: R = 1, W = 1, so R + W = N and the overlap is gone. The write is
  acknowledged by A alone, and the first reply to the read comes from C, which still has
  version 1. The client reads 5 after being told 7 was written. Read repair then fixes B and
  C, and the next read is correct, which is the **eventual consistency** these settings give.
- **sloppy-quorum**: B is down. Rather than fail the write, D takes B's copy with a hint
  that it belongs to B, and the write is acknowledged by A and D. This **sloppy quorum**
  keeps writes available. When B comes back, D hands the copy over and deletes its own:
  **hinted handoff**.
- **failed-write-visible**: W = 3 and C's put is lost, so only two acknowledge and the
  client is told the write failed. But A and B already stored version 2 and nothing removes
  it: a read from A returns 7, a read from C returns 5. A failed write is not undone.

## Cost

A write sends N messages and waits for W replies; a read sends N and waits for R. Latency is
that of the W-th or R-th fastest replica, so the slow replicas do not hold anyone up. Lowering
R makes reads faster and more likely to be stale; lowering W does the same for writes. Read
repair costs extra writes only when replicas disagree.

## Pitfalls

- **R + W > N is about quorums, not time.** Two writers racing can still leave replicas
  with different values for the same version unless versions come from a clock that orders
  them, which is why real stores use vector clocks or hybrid timestamps (see **Vector
  clocks**).
- **A sloppy quorum breaks the overlap.** With D standing in for B, a later read from B and
  C may not include any node that took the write. Availability is bought with consistency.
- **A failed write is not rolled back.** In **failed-write-visible** the client sees an
  error, retries or gives up, and readers may still see the value. Without a commit step,
  as in **Two-phase commit**, an error means "maybe".
- **Replies are scripted here.** Real replicas answer in whatever order the network allows,
  and timeouts decide when a missing replica counts as failed.

## In practice

Leaderless key-value stores use exactly this scheme, typically with
N = 3 and R = W = 2, a consistent-hashing ring, read repair, hinted handoff and a background
anti-entropy process that compares replicas with Merkle trees. Many let each request choose
its own R and W. Leader-based systems such as those built on **Raft leader election** or
**Paxos** use majority quorums too, but route every write through one leader so that writes
are ordered.
