## The idea

A distributed transaction changes data on several machines, for example taking money from an
account on one database and adding it to an account on another. Either every machine must apply
its part or none may. **Two-phase commit** (2PC) achieves this with one **coordinator** and a set of
**participants**:

1. **Prepare.** The coordinator writes `prepare` to its log and asks every participant whether it
   can commit. A participant that can makes its changes durable, writes `prepared` to its log and
   votes **yes**. From that moment it has promised to commit if told to, even after a crash, and it
   may no longer decide on its own. A participant that cannot commit writes `abort` and votes
   **no**; it can abort at once.
2. **Commit or abort.** If every vote is yes, the coordinator decides commit; if any vote is no, or
   a vote does not arrive before a timeout, it decides abort. It writes the decision to its log,
   which is the point of no return, and sends it to every participant. Each participant logs it,
   applies it and acknowledges. When all have acknowledged, the coordinator writes `end` and may
   forget the transaction.

In the **network** graph the coordinator is at the top. Each edge's label is the last message on
it: `prepare`, a vote, the decision, then `ack`. Participants are coloured **Prepared** after a yes
vote and **Committed** or **Aborted** once they know the outcome; a crashed machine is **Down**. The
text boxes below are the machines' logs, which are what survive a crash, and `time` counts ticks.

## Why it works

All participants reach the same outcome because only one machine decides: the coordinator, and only
once, by writing the decision to its log. Commit needs unanimity, so no participant that voted no
can be told to commit. A participant that voted yes waits for the decision, so it cannot abort while
another commits.

- **Every participant votes yes**: A, B and C log `prepared`, the coordinator logs `commit` at
  tick 2, and everyone commits. Four messages per participant: prepare, vote, decision, ack.
- **One participant votes no**: B logs `abort` and votes no. One no is enough: the coordinator
  logs `abort`, and A and C, which had prepared, abort too.
- **A participant has crashed**: C never answers. The coordinator cannot tell a slow participant
  from a dead one, so after waiting 3 ticks it times out and aborts. Aborting is always safe before
  the decision is logged, because no one can have committed yet. This **coordinator timeout** is
  what keeps a crashed participant from holding everyone up during the first phase. When C
  restarts, its empty log shows it never prepared, so it simply aborts.
- **The coordinator crashes after logging commit**: the decision is already in the log, but no
  participant has heard it. A, B and C have all voted yes, so they cannot commit (another might
  have voted no) and cannot abort (the coordinator might have decided commit). They **block**,
  holding their locks, for the 4 ticks the coordinator is down. When it restarts, its log says
  `commit`, and it sends the decision again.

## Cost

A transaction with n participants takes 4n messages and two round trips, and every participant
forces two records to its log, `prepared` and the decision, while the coordinator must force its
decision before it sends it.
Locks are held from prepare until the decision arrives, at least one full round trip. The real cost
is the blocking case: while the coordinator is down after the participants voted yes, their locks
stay held for as long as it takes to repair it.

## Pitfalls

- **Deciding before logging.** If the coordinator sent `commit` and then crashed before writing
  it, it could restart, find no decision and presume abort, while some participants have already
  committed.
- **A participant that times out after voting yes.** It must not abort on its own: the coordinator
  may have decided commit. It may only ask the coordinator, or other participants, what was
  decided. Before voting it may abort freely.
- **Forgetting too early.** The coordinator keeps the decision until every participant has
  acknowledged, since a participant that crashed may ask again later.
- **2PC is not fault tolerant.** It is a blocking protocol: one crashed coordinator can stall every
  prepared participant. It ensures agreement, not progress.

## In practice

Two-phase commit is the standard way databases and message queues take part in one transaction:
the X/Open XA interface, Java's JTA and Microsoft's DTC all implement it, and distributed SQL
databases such as Google Spanner and CockroachDB commit cross-shard transactions with it. To avoid
blocking, they replicate the coordinator's state with Paxos or Raft, so that a crashed coordinator
is replaced at once instead of being waited for. Three-phase commit removes blocking in theory but
assumes bounded message delays, and is rarely used.
