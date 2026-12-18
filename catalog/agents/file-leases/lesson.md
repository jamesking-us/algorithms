## The idea

Several agents work in one repository. If two of them edit the same file at the same time,
one overwrites the other. A lock prevents that: an agent claims the file, edits it, and
releases it. But a plain lock has a fatal weakness in a system where workers crash: an agent
that dies while holding the lock holds it for ever.

A **lease** is a lock that expires. The lease service records an owner and an expiry time.
While the owner is alive it sends a **heartbeat** every so often, and each heartbeat pushes
the expiry back. Anyone else who claims the file waits in line. If the heartbeats stop, the
lease runs out and passes to the next in line.

An expiry cannot tell a dead owner from a slow one, so the lease has a second part. Every
time the file is granted, its **fencing number** goes up by one, and the new owner is given
that number. Every write must carry the number it was granted under, and the file store
rejects a write whose number is lower than the file's current one.

The `files` table shows for each file its owner, the time its lease expires, its fencing
number and its content. The `timeline` has a row for each agent and file, and a column per
time unit: `get` the lease is granted, `hb` a heartbeat, `wr` a write, `rel` a release,
`wait` a claim that has to wait, `exp` the lease ran out. A lease lasts 5 time units here.

The agents are a script of timed actions, and a file's content is a single number that a
write adds to, so that a lost update shows up as a wrong sum. The lease table, the expiry
rule, the waiting line and the fencing check are the real mechanism.

## Why it works

The expiry gives **liveness**: whatever happens to an owner, the file becomes available
again within one lease time. The fencing number gives **safety**: the store accepts writes
in grant order only, so an owner whose lease has been given away cannot write any more, even
if it has not noticed. Neither part needs the agents to be well behaved or their clocks to
agree; the service and the store decide.

- **orderly-hand-over**: A holds `plan.md` and keeps it with a heartbeat while it writes
  twice. B claims it at time 2 and waits. When A releases at time 7 the lease passes to B at
  once, with fencing number 2.
- **crashed-owner**: A writes, sends one heartbeat at time 3 and is never heard from again.
  Its lease runs out at time 8 and B, who had been waiting since time 5, takes over.
- **paused-owner-fenced**: A is not dead, only stalled, as an agent is during a long model
  call. Its lease expires at time 7 and B gets the file under grant 2 and writes. At time 10
  A wakes up, still believing it is the owner, and writes under grant 1. The store rejects
  the write. A claims again, receives grant 3 with B's version of the file, and its change
  is added on top: the content ends at 18, with both updates in it.
- **paused-owner-no-fencing**: the same script with the check turned off. A's stale write
  lands on top of B's, the content ends at 16, and B's update is gone. The lease expired
  exactly as it should have and stopped nobody.

## Cost

Claim, heartbeat, write check and release are O(1) each. The running cost is the heartbeat
traffic, one message per held lease per interval, and the choice of lease time: a short lease
frees a crashed owner's files quickly but needs frequent heartbeats and expires on owners
that were merely slow; a long lease is calm and leaves others waiting. After a crash the
wait is up to one full lease time.

## Pitfalls

- **A lease alone does not give exclusion.** Between checking "do I still hold the lease?"
  and writing, any amount of time can pass. Only a check made by the store at the moment of
  the write closes that gap. The fourth input is the standard failure.
- **The store has to take part.** An ordinary file system does not check fencing numbers. In
  practice the check is a compare-and-swap on a version: the write names the version it was
  based on and is refused if the file has moved on.
- **A heartbeat proves the process is alive, not that it is getting anywhere.** An agent
  stuck in a loop can renew for ever. Put a limit on how long one owner may hold a lease.
- **Several files, several leases, deadlock.** A waits for B's file while B waits for A's.
  Claim files in a fixed order, or all at once.
- **Clocks.** The script has one clock. Real owners and services disagree about the time, so
  an owner should stop writing somewhat before it believes its lease ends.
- **Nothing here is measured.** The times are chosen to make the hand-overs easy to follow.

## In practice

Leases with heartbeats are how distributed lock services, leader election and cluster
membership work, and fencing numbers (also called epochs or generation numbers) are how
storage systems keep a deposed leader from writing. Agent teams use the same pattern for a
shared task board or a set of files: a claim that expires means a crashed or abandoned
worker does not block the others. Version control has the fencing check built in, in its
optimistic form: a push that is not based on the current head is rejected, and the agent
must fetch, merge and try again. That is the third input, without the lease.
