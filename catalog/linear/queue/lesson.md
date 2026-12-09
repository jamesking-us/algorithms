## The idea

A queue is a line. New values join at the **back** and values leave from the **front**, so
whatever arrived first leaves first: first in, first out (FIFO). The two operations are
**enqueue** (join) and **dequeue** (leave).

This queue is built from singly linked nodes. On screen each box is a node and each arrow is
its link to the node that arrived after it. The label `front` sits under the next value to
leave and `back` under the newest one. In **Values leave in the order they arrived**, 5, 12, 8
and 3 go in and come out as 5, 12, 8.

## Why it works

The nodes always form one chain from `front` to `back`, in order of arrival.

- **Enqueue:** create a node, point the old back node at it, move `back`.
- **Dequeue:** read the front node's value, move `front` along its link, release the node.

Neither touches any other node, so both take the same time however long the line is.

The directions are not arbitrary. Leaving happens at the head of the chain because the head
can be removed without knowing any other node. Removing at the tail of a singly linked chain
would mean finding the node before it, which is a walk along the whole line. Joining at the
tail is cheap only because the queue keeps `back`; without it, every enqueue would walk too.

When the last value leaves, `front` runs off the end and becomes `null`, and `back` must be
set to `null` with it. **Emptying the queue: front and back both become null** shows this,
then a dequeue and a peek that have nothing to return, then a new value that both labels
point to.

## Cost

| Operation | Time |
|---|---|
| Enqueue | O(1) |
| Dequeue | O(1) |
| Peek at the front | O(1) |

Space is one node per value, and each node carries a link as well as its value. There is no
capacity: the queue grows as long as memory lasts.

## Pitfalls

- **Forgetting `back` when the queue empties.** If only `front` is cleared, `back` still
  refers to a node that has been released, and the next enqueue links the new node to it.
- **Dequeue or peek on an empty queue.** Decide what happens and check for it. Here the
  operation is refused and returns nothing.
- **A queue on a plain array, removing from index 0.** Every dequeue then shifts all the
  other values: O(n). A queue in an array needs the circular buffer's trick instead.

## In practice

Queues hold work that must be handled in order of arrival: print jobs, network packets,
messages between threads. Breadth-first search uses one to visit nodes in order of distance.

Standard libraries usually build their queues on arrays rather than linked nodes, because
that avoids one allocation per value. C++ has `std::queue`, C# has `Queue<T>`, and in Java
the `Queue` interface is implemented by `ArrayDeque` and `LinkedList` among others. In Python
use `collections.deque` with `append` and `popleft`; `list.pop(0)` works but is O(n).
