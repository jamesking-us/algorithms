## The idea

A Lamport clock squeezes everything a process knows into one number, and so it cannot tell
whether two events are causally related or merely concurrent. A **vector clock** keeps one counter
per process instead. Entry r of process q's vector is the number of events of process r that q
has heard of, directly or through a chain of messages:

1. At every event, process q adds one to its own entry, q.
2. Every message carries the sender's whole vector.
3. On receiving a message, q first takes the entry-by-entry maximum of its vector and the
   message's, and then ticks its own entry (rule 1).

The run is the same as in the Lamport clocks topic, so the **timeline** looks the same: one line
per process, a dot per event, and a line for each message once it is received. The **clocks**
table holds each process's current vector (row = process, column = entry). The **messages**
table holds the vector each message carries, in flight until it is delivered, and the **vectors**
table keeps the vector of every event, a row per event.

After the run, the queries compare the vectors of two events entry by entry. The second event's
row is highlighted. In the first event's row each entry is coloured **Smaller**, **Larger** or
**Equal** than the entry below it, and the verdict follows from the colours.

## Why it works

V(x)[r] counts exactly the events of process r that lie in the past of x, x included. Rule 3
copies in everything the sender knew, and rule 1 counts x itself. If x → y, everything in x's
past is also in y's past, and y itself is not in x's, so V(x) ≤ V(y) in every entry and the two
differ. If neither happened before the other, x's own entry is larger in V(x) (y has not heard of
x) and y's own entry is larger in V(y). So:

- x → y exactly when no entry of V(x) is larger and at least one is smaller;
- y → x in the mirror case;
- otherwise x and y are **concurrent**: one entry is smaller and another larger.

The three inputs reuse the Lamport runs and ask the questions Lamport clocks could not answer:

- **Three processes**: a = [1,0,0] and g = [2,2,3], so a happened before g. c = [0,0,1] and
  i = [2,3,0] are concurrent, even though their Lamport clocks were ordered 1 < 5. The last query
  puts the later event first: k = [2,4,4] is larger than d = [2,1,0], so d happened before k.
- **Two events with equal Lamport clocks**: h and j both had Lamport clock 6. Their vectors,
  [3,5] and [0,6], disagree in both directions, so they are concurrent: j on B has not heard of
  anything A did, and h has not heard of j. The other two queries, b before h and g before k,
  follow the two messages.
- **Messages cross and overtake each other**: the two first sends a = [1,0,0] and b = [0,1,0] are
  concurrent, and b happened before e, the receive of b's message on A.

## Cost

Every event costs O(n) for n processes: the maximum on receive, and copying the vector into each
message. Every message carries n integers, and comparing two events is O(n). Charron-Bost showed in
1991 that no scheme can capture concurrency exactly with fewer than n entries in general, so the
size is the price of exactness, not a weakness of this design.

## Pitfalls

- **Not ticking on receive.** A receive is an event too. Without its own tick, a process that
  knew nothing new gets exactly the message's vector, and the receive becomes indistinguishable
  from the send.
- **Comparing with "sum" or "max".** The order is the entry-by-entry partial order. No single
  number derived from the vector preserves concurrency.
- **Equal vectors.** Two different events never have equal vectors, because each event ticks its
  own entry. If they do, something is broken.
- **Growth.** The vector has one entry per process that has ever taken part. Systems with many
  short-lived clients prune or compress it, and pruning can make concurrent writes look ordered.

## In practice

Vector clocks (Fidge and Mattern, 1988) detect conflicting updates in replicated stores. Amazon's
Dynamo and Riak attach a vector (a *version vector*, one entry per replica) to every object: if one
version's vector dominates another's, the older one is discarded; if they are concurrent, both are
kept as siblings and the application merges them. Distributed debuggers use vector clocks to find
races, and causal-consistency protocols use them to delay a message until everything it depends on
has been delivered.
