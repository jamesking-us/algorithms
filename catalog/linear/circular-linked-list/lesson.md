## The idea

In an ordinary linked list the last node's link is null. In a circular linked list it
points back to the first node, so the nodes form a ring. Following `next` never runs off
the end: it comes round again.

The list is known by a pointer to its **tail**, the last node, and not to its head. That
looks backwards until you notice that the head is `tail.next`, one step away. One pointer
therefore reaches both ends at once, which an ordinary singly linked list needs two
pointers to do.

On screen the ring is drawn as a row from head to tail, and the one long link runs from
the tail back under the row to the head. In **Build, rotate, remove**, compare
`push_front` and `push_back`: they make exactly the same two links, placing the new node
between the tail and the head. The only difference is that `push_back` then moves `tail`
on to the new node. Whether a node is "first" or "last" in a ring is only a matter of
where the tail pointer stands.

**Rotating** shows the same thing: `tail = tail.next` changes no link at all, and yet the
old head is now the tail and every other node has moved one place forward.

## The Josephus problem

n people stand in a ring. Counting round, every k-th person leaves, and the count goes on
from the next person. Who is left?

A circular list is the natural model: counting past the end needs no special case. The
code keeps `prev`, the node before the one being counted, because unlinking a node from a
singly linked list needs the node before it. To remove every third node it moves `prev`
forward twice and removes the node after it.

In **Josephus: 7 in a ring, every 3rd leaves** the order of removal is 3, 6, 2, 7, 5, 1
and the survivor is 4. With **every 2nd**, six people leave in the order 2, 4, 6, 3, 1,
and 5 is left.

## Why it works

The ring has one rule: starting from any node and following `next`, you visit every node
once and return to where you began. Each operation keeps it.

- Inserting a node after the tail gives the new node the tail's old link, then points the
  tail at it. The ring is one node longer and still closed.
- Removing the node after `prev` points `prev` past it. The ring is one node shorter and
  still closed. If the removed node was the tail, `prev` is the new tail.
- A ring of one node links to itself. Removing it leaves no ring, and `tail` becomes
  null: the one place where null appears. See **One node, then none**.

## Cost

| Operation | Time |
|---|---|
| Push at the front or the back | O(1) |
| Pop from the front | O(1) |
| Rotate by one | O(1), no links change |
| Pop from the back | O(n): the node before the tail must be found |
| Find a value or reach position i | O(n) |
| Josephus with n people and step k | O(n · k) |

Space is one link for each node, as in any singly linked list.

## Pitfalls

- **Loops that wait for null.** `while node is not None` never ends on a ring. Stop when
  the walk comes back to the node it started from, and take care to visit that node once,
  not zero times or twice.
- **The one-node ring.** Its node is its own successor. Code that removes "the node after
  prev" must notice when that node is `prev` itself.
- **The empty ring.** There is no tail to start from, so every operation needs that case.
- **Losing the tail.** Removing the tail without moving the tail pointer leaves it
  pointing at a node that is no longer in the ring.
- **Keeping a head pointer as well.** It is redundant, and two pointers that must agree
  are two chances to get it wrong.
- **Counting from the wrong node in Josephus.** The count starts at the head, so `prev`
  starts at the tail, and after a removal the count resumes at the node after `prev`
  without moving it.

## In practice

Round-robin scheduling is the classic use: the processes that are ready to run sit in a
ring and the scheduler keeps rotating. The same shape serves any set of things taken in
turn with no first or last: players in a game, connections in a pool, the buffers of a
streaming pipeline. Many doubly linked lists in systems code are circular with one
sentinel node, the Linux kernel's `list_head` among them, because a ring has no null
links and so needs no special cases for the ends. For the Josephus problem itself there
is a recurrence that finds the survivor in O(n) time without any list, and a closed form
when k = 2; the simulation here is the version that shows what happens.
