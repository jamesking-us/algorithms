## The idea

**Paxos** and **Raft leader election** tolerate replicas that crash. A **Byzantine**
replica is worse: it keeps running and lies, telling one replica one thing and another
something else. Practical Byzantine fault tolerance (PBFT) keeps n = 3f + 1 replicas in
agreement on the order of client requests as long as at most f of them are Byzantine.
Here n = 4 and f = 1.

Two client requests, `a` and `b`, are waiting. One replica is the **primary** of the current
**view**. For one sequence number it runs three phases:

1. **Pre-prepare**: the primary tells every backup "request a goes at this number".
2. **Prepare**: each backup that accepted it tells all the others. A replica that has the
   pre-prepare and 2f matching prepares is **prepared**.
3. **Commit**: each prepared replica tells all the others. A replica with 2f + 1 matching
   commits **executes** the request and replies to the client, which accepts a result once
   f + 1 replicas agree on it.

The `replicas` graph shows the messages of the current phase on its edges and marks each
replica as **Primary**, **Prepared**, **Executed** or **Byzantine**. The
`log` table counts what each replica has received: the pre-prepare it accepted, prepares and
commits for each request, what it executed, and view-change votes.

The quorum logic and the three phases are real. What a faulty replica sends is given in the
input, standing in for an adversary. Signatures, the client's request messages, checkpoints
and the full view-change protocol, which carries proofs of what was prepared, are left out:
the view change here is a simplified version that only shows its purpose.

## Why it works

Any two sets of 2f + 1 replicas out of 3f + 1 share at least f + 1 replicas, so at least one
honest one. An honest replica prepares or commits only one request for a number, so two
quorums cannot both back different requests.

- **all-honest**: R0 proposes `a`, every backup prepares it, every replica commits it and
  all four execute it. The client gets four matching replies.
- **lying-backup**: R3 sends `b` to R0 and R2 and `a` to R1. Each honest replica still has
  2 matching prepares from the others and then 3 matching commits, so R0, R1 and R2 execute
  `a`. One liar cannot reach a quorum on its own.
- **equivocating-primary**: the primary R0 is the liar. It tells R1 `a`, R2 `b` and R3
  nothing. No request gets 2f matching prepares anywhere, so nothing executes and no wrong
  request does either. The timers expire, the replicas vote for view 1, and R1, with
  2f + 1 = 3 votes, becomes primary and proposes `a` again. This time R1, R2 and R3 execute
  it: the protocol stays **safe** while the primary lies and becomes **live** again once an
  honest replica leads.
- **two-faults**: R0 and R3 are both faulty, more than f = 1. R0 equivocates as before, and
  R3 backs each side to its audience. R1 executes `a` and R2 executes `b` at the same number.
  The bound n ≥ 3f + 1 is exactly what this input breaks.

## Cost

Each request costs O(n²) messages, because in the prepare and commit phases every replica
talks to every other one, and three message delays from pre-prepare to execution. That
quadratic cost is why PBFT is used with small groups. A view change is more expensive again,
since it carries proof of every prepared request.

## Pitfalls

- **f is a promise, not a measurement.** The protocol is correct only while at most f
  replicas are faulty, and **two-faults** shows what happens otherwise. Replicas must fail
  independently: four copies of the same software with the same bug are one fault.
- **Liveness needs timing assumptions.** Safety holds whatever the network does, but a
  faulty primary can only be replaced when timers expire, so progress assumes messages
  eventually arrive in bounded time.
- **Messages must be authenticated.** Without signatures or message authentication codes a
  faulty replica could forge prepares from honest ones. They are not modelled here.
- **The simplified view change hides the hard part.** A real new primary must re-propose
  any request that may have been prepared in the old view, using the proofs in the
  view-change messages.

## In practice

Byzantine agreement is used where participants do not trust one another: permissioned
ledgers, replicated certificate and key services, and systems run jointly by several
organisations. Newer protocols in the same family cut the quadratic messages to linear by
having the leader collect votes and use threshold signatures, and rotate the leader every
block. Crash-tolerant systems inside one organisation usually use **Raft leader election**
or **Paxos**, which need only 2f + 1 replicas.
