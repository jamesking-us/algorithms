## The idea

Each core of a multicore processor has its own cache, so the same memory line can sit in several
caches at once. If one core writes its copy, the others must not go on reading the old value. A
**coherence protocol** keeps the copies consistent, and **MESI** is the classic one. Every copy of a
line is in one of four states:

- **M**odified: the only copy, and it has been written; memory is out of date.
- **E**xclusive: the only copy, unchanged; the core may write it without telling anyone.
- **S**hared: one of possibly several unchanged copies; the core must ask before writing.
- **I**nvalid: not usable.

The `caches` table has a row per core and a row for `memory`, and a column per memory line (A, B, ...,
two words each). A cell shows the state and the words, such as `S 0,7`, coloured by state. Cores and
memory are joined by one shared **bus**. A core that misses, or wants to write a line it does not own,
puts a message on it, and every other cache **snoops** the bus and reacts:

- **read**: "I want a copy". A cache holding it Modified writes it back to memory first; all copies
  become Shared. If nobody else has it, the reader gets it Exclusive.
- **read-excl** (read for ownership): "I want to write a line I do not have". Every other copy is
  invalidated in the same message.
- **invalidate**: "I have it Shared and am about to write". The other copies become Invalid.
- **write-back**: a Modified line goes back to memory, when another core asks for it or when its slot
  is needed for another line.

The `program` queue holds the operations still to run, the `bus` variable shows the message the current
one causes, and the `bus messages` counts add up the traffic. The protocol is the real one; the machine
is a toy, with one or two cache slots per core, two-word lines and no timing.

## Why it works

The invariant is simple: for each line, **either one cache holds it Modified or Exclusive, or any
number hold it Shared**, never a writer alongside readers. Every transition keeps it. A writer must
first make itself the only holder (read-excl or invalidate), and a reader of a Modified line forces the
owner to write it back and drop to Shared. So a read always sees the last write.

- **write-invalidates**: cores 0 and 1 read A (Exclusive, then both Shared). Core 1 writes: one
  invalidate, and core 0's copy turns Invalid. When core 0 reads again, core 1 writes A back and both
  share the new value. 10 operations, 10 messages, 2 of them write-backs.
- **read-sharing**: only reads. The first reader of each line holds it Exclusive, later readers share
  it, and memory never needs updating: 4 messages for 9 operations, the rest are hits.
- **false-sharing**: two cores write **different** words of line A. Coherence works per line, not per
  word, so each write takes the whole line away from the other core, with a read-excl and a write-back
  each time. Halfway through, core 1 moves its counter to line B: after one last transfer of A and one
  read-excl of B, both cores write their own lines without any traffic. 14 messages, 6 write-backs,
  all but one message in the first seven operations.
- **producer-consumer**: core 0 writes data into line B and then a flag into line A; core 1 reads
  the flag and then the data. Core 1's first read gets A Exclusive and its second read of the flag hits
  with no traffic. Each hand-off then costs messages: the producer takes A with a read-excl, and every
  read by the consumer makes the producer write its Modified line back. The second round finds both
  lines Shared, so the producer needs only invalidates. 13 messages for 12 operations, 4 write-backs.

## Cost

A hit costs no bus traffic at all. A miss or an upgrade costs one bus message, and every other cache
has to check its tags against it: O(cores) snoops per message. A snooping bus is therefore limited to a
few dozen cores. Larger machines keep a **directory** per memory line that records which caches hold
it and send messages only to those.

## Pitfalls

- **False sharing** (**false-sharing**) is the most common way MESI hurts performance: unrelated
  variables that happen to share a cache line are bounced between cores. The fix is to pad or align
  per-thread data to separate lines.
- **Coherence is not consistency.** MESI makes each line consistent on its own; the order in which a
  core sees writes to **different** lines is the memory model's business, and real processors need
  fences for it. The producer-consumer pattern here works because this toy runs one operation at a time.
- **Spinning on a shared flag** is cheap only while it hits the local copy. Spinning with an atomic
  write instead (test-and-set) makes every iteration a read-excl; see **Fair spinlocks and
  read-copy-update**.
- **This is a toy.** Real caches have many lines per set, several levels, write buffers and
  transient states between M, E, S and I while messages are in flight.

## In practice

MESI was described by Papamarcos and Patel in 1984 and, with variants, is used in essentially every
multicore processor. Common extensions add an **O**wned state (MOESI), which lets a cache supply a
modified line without writing it to memory first, or a **F**orward state (MESIF), which picks one sharer
to answer requests. Lock-free code such as the **Lock-free queue** is written with these costs in mind:
every compare-and-swap is a read for ownership of a line.
