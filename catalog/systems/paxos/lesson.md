## The idea

**Consensus** asks a set of processes to agree on one value, even though messages are slow, some
processes crash and several may propose different values at once. **Paxos** (Lamport, 1989/1998)
solves the single-decree case: it chooses one value, and no two processes ever learn different
values. There are two roles:

- **Proposers** suggest values. Each attempt carries a **proposal number**, unique and higher than
  any the proposer has seen.
- **Acceptors** vote. A value is **chosen** once a majority of acceptors has accepted the same
  proposal.

A proposal goes through two phases, each a round trip to the acceptors:

1. **Prepare / promise.** The proposer sends `prepare n`. An acceptor that has not promised a higher
   number promises to ignore any proposal numbered below n, and reports the highest-numbered
   proposal it has already accepted, if any.
2. **Accept / accepted.** With promises from a majority, the proposer sends `accept n: v`. Here v
   must be the value of the highest-numbered accepted proposal reported in the promises; only if
   none was reported may the proposer use its own value. An acceptor accepts unless it has promised
   a higher number, in which case it rejects.

In the **cluster** graph, proposers P1 and P2 are on the left and acceptors A1 to A3 on the right.
Labels on the links are messages in flight. The **proposers** table shows each proposer's current
number, its promises and accepts so far, and its value; the **acceptors** table shows the number each
acceptor has promised and the proposal and value it has accepted. A proposer is **Preparing**,
**Accepting**, **Backing off** after a rejection, or has **Learned** the chosen value. An acceptor
turns **Promised**, then **Accepted**; one that has crashed is **Down**.

## Why it works

Any two majorities share at least one acceptor. Suppose proposal n with value v is chosen, accepted
by a majority. Every later proposal m > n needs promises from a majority, so at least one promise
comes from an acceptor that accepted n, or a higher proposal. By induction every proposal between n
and m carries v, so the highest accepted proposal reported to m carries v, and m must propose v.
Once chosen, the value never changes. The promises keep an older proposal from sneaking in later: an
acceptor that has promised m rejects anything numbered below m.

- **One proposer, no competition**: P1 sends `prepare 1`, gets promises from a majority, sends
  `accept 1: 10` and gets it accepted by a majority. Two round trips choose 10.
- **P2's higher number overtakes P1's accept**: P2's `prepare 2` reaches A1 before P1's
  `accept 1: 10`, so A1 rejects it. P2 gets its own value 20 accepted. P1 backs off, tries again with
  proposal 3, learns from the promises that proposal 2 accepted 20, and so it proposes 20, not 10.
  P1's value lost, but nobody disagrees.
- **A1 accepted P1's value before P2 asked**: A1's promise to P2 reports "accepted 1: 10". P2 must
  propose 10, even though 10 was not yet chosen when it asked. Its proposal 2 is chosen with value
  10, and P1's retry adopts 10 too.
- **A3 has crashed**: A1 and A2 are still a majority of three, so P1's value 10 is chosen. When P2
  arrives later it can only reach those same two acceptors, which report the accepted 10, and P2
  carries 10 forward.

## Cost

Without competition one value takes two round trips: 4n messages for n acceptors, plus messages to
learners. With competition there is no bound: two proposers can keep preempting each other with
ever higher numbers (duelling proposers), and no value is chosen while it lasts. In theory this is
unavoidable: no deterministic algorithm guarantees consensus in an asynchronous system with a crash
(the FLP result). In practice random back-off, as here, or a single distinguished proposer ends it.
Each acceptor stores only its promised number and its accepted proposal and value. A cluster of
2f + 1 acceptors survives f crashed acceptors.

## Pitfalls

- **Forgetting promises.** An acceptor must store its promise and accepted proposal on stable
  storage before replying; one that restarts with no memory can accept an older proposal and break
  safety.
- **Proposing your own value regardless.** The rule "adopt the highest-numbered accepted value" is
  what makes Paxos safe; a proposer that skips it can make two different values chosen.
- **Reusing proposal numbers.** Two proposers must never use the same number. Here P1 uses 1, 3,
  5, ... and P2 uses 2, 4, 6, ..., which a common scheme generalises as (round, proposer id).
- **Assuming an accepted value is chosen.** A value accepted by a minority can still be replaced:
  only a majority of acceptances on one proposal makes it final.
- **Livelock.** Without back-off or a leader, duelling proposers can starve each other forever.

## In practice

Single-decree Paxos chooses one value; real systems run **Multi-Paxos**, a sequence of instances
with a stable leader that skips phase 1 for each new command. Google's Chubby lock service and
Spanner use Paxos to replicate their logs, and so do Apache Cassandra's lightweight transactions and
many cloud storage systems. Raft and ZooKeeper's ZAB are leader-based protocols in the same family,
designed to be easier to understand and implement.
