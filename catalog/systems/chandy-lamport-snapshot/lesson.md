## The idea

A **global snapshot** is a picture of a distributed system: the state of every process and every
message still travelling between them. It answers questions such as "how much money is in the bank",
"is the computation deadlocked" or "where do we restart after a crash". Nobody can stop the system
to take it, and there is no shared clock, so the processes would record their states at different
moments, and a message could then be counted twice or not at all.

The **Chandy-Lamport algorithm** (1985) records a consistent snapshot while the system keeps running.
It needs FIFO channels, and it adds a special message, the **marker**:

- The **initiator** records its own state and sends a marker on every outgoing channel.
- When a process receives its **first marker**, on channel c, it records its own state, records c
  as **empty**, and sends a marker on every outgoing channel.
- After a process has recorded its state, each message that arrives on a channel c belongs to c's
  recorded state, until the marker arrives on c. Then c is finished.

The snapshot is complete once every process has recorded its state and every channel has received
its marker.

Here the processes pass **tokens**. The number beside a process is the tokens it holds now; the
label on a channel lists the messages in it, oldest first, with M for a marker. The **snapshot**
table fills with the recorded tokens of each process and each channel. A process turns
**Recorded** when it records its own state. A channel is **Recording** from the moment its receiver
has recorded until the marker arrives on it, and then it is **Recorded** too.

## Why it works

Think of the moment each process records its state as a line through time, the **cut**. Each message
is sent either before or after its sender's cut, and is received either before or after its
receiver's cut. A message sent after the cut cannot be received before it: on a FIFO channel the
marker was sent first, so it arrives first and makes the receiver record before taking the message.
That rules out a message received in the snapshot but never sent, the only kind of inconsistency.
Every message sent before the cut and received after it is exactly a message that arrives between
the receiver's recording and the marker on that channel, and that is what the channel records. So
every token is counted once: in a process or in a channel.

- **A starts the snapshot while tokens are in flight**: B has sent 4 tokens to A that have not
  arrived yet. They arrive after A has recorded but before B's marker, so the channel from B to A
  records 4. Later C's 5 tokens, sent before C's marker, land in the channel from C to B. The
  recorded states add up to 30, the total the system started with, although no process ever held
  that picture at one moment.
- **A and C start snapshots at the same time**: the two sets of markers do not make two snapshots;
  they make one. Each process records once, at its first marker, from whichever initiator. C's own
  recording catches B's 6 tokens in the channel from B to C.
- **Four processes on a one-way ring**: B starts, and the marker goes round B, C, D, A. A sends two
  messages to B before the marker reaches it, and both arrive at B after B has recorded, so the
  channel from A to B records both, 2 and 1.

## Cost

For a system with e channels, a snapshot sends exactly e markers, one per channel. Each process
records its own state once, and the recorded channel states hold at most the messages that were in
flight across the cut. The snapshot takes as long as a marker needs to reach every process, about
the diameter of the network in message delays. Processes are never paused.

## Pitfalls

- **Non-FIFO channels.** If a message can overtake the marker, the receiver may take a
  post-snapshot message before recording, and the snapshot is inconsistent. Without FIFO,
  algorithms such as Lai-Yang colour messages instead of relying on markers.
- **Stopping at the first marker.** A process that records its state is not finished: it must keep
  recording each incoming channel until that channel's marker arrives.
- **Recording the outgoing channels.** Each process records only its incoming channels. Recording
  outgoing ones as well counts in-flight messages twice.
- **Concurrent snapshots.** Two initiators of the same snapshot are fine, but distinct snapshots must
  carry distinct ids, so that their markers are not confused.
- **The snapshot is not a moment.** It is a state the system could have passed through, not one it
  necessarily did. That is enough for stable properties such as termination or deadlock, which stay
  true once they become true.

## In practice

Apache Flink checkpoints its streaming jobs with a variant of the algorithm (asynchronous barrier
snapshotting): barriers play the part of markers and flow with the data, and each operator saves its
state when the barriers from all its inputs have arrived, so the channels need no recording. Other
stream processors, distributed debuggers and checkpointing libraries for parallel programs (MPI)
build on the same idea. Detecting termination and distributed deadlock are classic uses.
