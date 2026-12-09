## The idea

Raft keeps a replicated log consistent by giving one server, the **leader**, the job of deciding
the order of entries. This topic shows the first half of Raft, choosing that leader, in a cluster of
five servers.

Time is divided into **terms**, numbered 1, 2, 3, ..., and each term has at most one leader. Every
server is a follower, a candidate or the leader:

- A **follower** waits for messages. If its **election timeout** passes with no word from a leader,
  it becomes a candidate. Every timeout is drawn at random, here 6 ticks plus a random extra from
  the shared generator.
- A **candidate** starts a new term, votes for itself and sends a **RequestVote** to every other
  server. A server grants its vote to the first candidate that asks in a term, and to no other in
  that term. A candidate that collects a majority, 3 of 5, becomes the leader. If its timeout
  passes first, it tries again in the next term.
- The **leader** sends **heartbeats** every 2 ticks. A heartbeat resets the follower's timer, so as
  long as the leader is alive no one else stands.
- Any message with a higher term than the receiver's makes the receiver adopt that term and step
  down to follower. A message with a lower term is ignored.

In the **cluster** graph, each server shows its current term. Candidates and the leader are
coloured, a crashed server is marked **Down**, and a **Vote** edge joins each server to the
candidate it voted for in its current term. A flash on an edge is a message arriving. The
**servers** table lists each server's vote (the number of the server it voted for), the votes a
candidate has collected, and the tick at which its timer fires next. The leader has no timer.

## Why it works

**Election safety** follows from counting: each server casts at most one vote per term, and a
majority is more than half, so two majorities of the same five servers always share a server. Two
leaders in one term would need that server to have voted twice.

**Liveness** depends on randomness. If every follower waited the same time, they would all stand
together, vote for themselves and split the vote forever. Random timeouts make it likely that one
server times out first and gathers its votes before anyone else stands:

- **Random timeouts**: S3's timer fires at tick 6, well before the others. Its requests arrive at
  tick 7, all four grant their vote, and with 3 of 5 votes at tick 8 it leads term 1. From then on
  its heartbeats keep pushing every other timer back.
- **Close timeouts and slow messages**: S1, S4 and S5 all time out at tick 6 and S2 one tick
  later. Each votes for itself, only S3 is left to vote, and it picks S1: 2 votes, not enough. At
  tick 12 S1 and S5 time out again and stand in term 2. This time S1 gets 3 votes at tick 14, and
  S5, still a candidate, steps down when S1's heartbeat reaches it.
- **The leader crashes**: S3 leads term 1 and crashes at tick 12. Its heartbeats stop, S2 times out
  at 17 and wins term 2. When S3 restarts at 26 it is a follower in term 1; the first heartbeat
  from S2 carries term 2, and S3 adopts it.
- **Equal timeouts**: with no randomness at all, the five servers time out at the same tick,
  all vote for themselves, and every term ends in a split vote. No leader is ever elected.

## Cost

A successful election costs one round of RequestVote and replies: 2(n − 1) messages for n servers.
A leader then sends n − 1 heartbeats per interval. With an election timeout T well above the
message delay, a split vote is unlikely and each extra round costs about T. The Raft paper
suggests timeouts of 150–300 ms, an order of magnitude above a typical round trip, so most elections
finish in one round.

## Pitfalls

- **Voting twice in a term.** The vote must be remembered (in Raft, written to disk) before it is
  granted, and a restarted server must keep it. Otherwise one server can help elect two leaders.
- **Not resetting the timer.** A follower resets its timer when it grants a vote and when it hears
  a heartbeat. If it forgets, it interrupts working leaders with needless elections.
- **Heartbeats slower than timeouts.** The heartbeat interval plus the message delay must be well
  below the shortest timeout, or followers will time out between heartbeats.
- **Ignoring higher terms.** A leader or candidate that sees a higher term must step down at once;
  the crashed leader in **The leader crashes** would otherwise come back and act as leader of a term
  that has already moved on.
- **This is only the election.** Full Raft also refuses votes to candidates whose logs are behind,
  so that the new leader holds every committed entry. Without that rule, election safety alone does
  not keep the log safe.

## In practice

Raft (Ongaro and Ousterhout, 2014) was designed to be easier to understand than Paxos. It runs the
coordination stores etcd (behind Kubernetes) and Consul, the metadata layer of Kafka (KRaft), and
the replication of databases such as CockroachDB, TiKV and MongoDB's replica sets, which use a
Raft-like election. Production systems add a *pre-vote* round, in which a server first checks that
it could win before it raises its term, so that a server cut off from the others does not disrupt
the cluster with ever higher terms when it reconnects.
