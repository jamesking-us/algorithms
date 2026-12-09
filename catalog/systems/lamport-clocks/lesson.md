## The idea

In a distributed system there is no shared clock, and the machines' own clocks drift. What can
still be known is **cause and effect**: event x *happened before* event y (written x → y) if they
are on the same process and x came first, or x sent a message that y received, or a chain of such
steps leads from x to y. Two events with no such chain either way are **concurrent**: neither
could have influenced the other.

Leslie Lamport's clocks give every event a number that respects this order with one counter per
process and three rules:

1. Before each local event or send, the process adds one to its counter.
2. Every message carries the sender's counter as a **stamp**.
3. On receiving a message, the process sets its counter to max(own counter, stamp) + 1.

On the **timeline** each process is a horizontal line, the first at the top, and time runs to the
right. Each dot is an event, labelled with its name and its clock (`d:3` is event d with clock 3).
A message appears as a line from its send to its receive once it has been received. The **clocks**
table holds each process's counter, and the **messages** table holds each message's stamp, marked
as in flight until it is delivered.

After the run, the queries pick two events. Everything that happened before the second one lights
up, so you can see at once whether the first event is in its past.

## Why it works

The **clock condition** says that if x → y then C(x) < C(y). Each step of a chain increases the
clock. Along a process line, rule 1 adds one. Across a message, rule 3 makes the receive larger
than the stamp, which is the clock of the send. A chain of steps therefore gives a strictly
increasing sequence of clocks.

The converse is false, and the queries show it:

- In **Three processes**, a → g (a reaches g through the messages m1 and m2), and 1 < 5. But c on
  process C and i on process B are concurrent: the highlighted past of i holds a, b, d and e, and
  not c, and c reaches B only later, through m4. Their clocks are still ordered, 1 < 5. A smaller clock does not mean
  happened before.
- In **A busy process writes to an idle one**, A sits at clock 2 while B ticks through five
  events. B's message m1 carries stamp 5, so A's clock jumps from 2 to 6 at h. The later events h
  and j both have clock 6: equal clocks are always concurrent, because x → y would force
  C(x) < C(y).
- In **Messages cross and overtake each other**, A and B each send first, so a and b both get
  clock 1, and their messages cross. C receives m4 before m3 even though m3 was sent earlier:
  nothing in the rules needs messages to arrive in order.

What the clocks do give is the contrapositive: if C(x) ≥ C(y), then x did not happen before y. And
sorting events by (clock, process number) yields a **total order** that extends happened-before,
which is all that algorithms such as a distributed mutual exclusion queue need.

## Cost

Each event costs O(1): one comparison and one increment. Each message carries one integer, and
each process stores one. This is as cheap as ordering can be. The price is information: a single
number cannot tell "happened before" from "concurrent". Vector clocks can, at a cost of one
counter per process on every message.

## Pitfalls

- **Reading the order backwards.** C(x) < C(y) does not mean x caused y. Only the other direction
  holds.
- **Forgetting the +1 on receive.** Setting the counter to max(own, stamp) without adding one gives
  the receive the same clock as the send, which breaks the clock condition.
- **Stamping before ticking.** The send must tick first and then stamp the new value; otherwise the
  stamp equals the previous event's clock and the order is lost.
- **Ties.** Different processes can reach the same value, like a and b in **Messages cross and
  overtake each other**. A total order needs a tie-breaker such as the process id.
- **Not wall-clock time.** A Lamport clock counts causally relevant steps, not seconds; an idle
  process's clock stands still for any length of real time.

## In practice

Lamport's 1978 paper, "Time, Clocks, and the Ordering of Events in a Distributed System", is one of
the most cited in computer science. Lamport timestamps order writes in replicated logs, break ties in
distributed mutual exclusion (Ricart–Agrawala), and appear as logical or hybrid logical clocks in
databases such as CockroachDB and MongoDB, which combine the counter with physical time so that
timestamps stay close to the wall clock while still respecting causality.
