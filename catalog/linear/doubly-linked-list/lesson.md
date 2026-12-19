## The idea

A singly linked list can only be walked forwards, because each node knows only the node
after it. A doubly linked list gives every node a second link, `prev`, to the node before
it. The list remembers both ends: `head` and `tail`.

On screen each box is a node. Between two neighbours there are two arrows: the upper one is
`next`, pointing right, and the lower one is `prev`, pointing left. The labels under the
boxes are the variables the code is holding: `head`, `tail`, and `cur` while it walks.

## Why it works

One rule holds between operations: if node A's `next` is B, then B's `prev` is A. The head
has no `prev` and the tail has no `next`. Every operation changes a few links and leaves
that rule true again.

- **Add at either end:** point the new node at the old end, point the old end back at it,
  then move `head` or `tail`.
- **Insert after a node:** four links change. First the new node's own two, `prev` and
  `next`; while that happens it hangs above the row and the list is untouched. Then the two
  links in the list that must point at it. Watch **Insert in the middle: four links change**.
- **Unlink a node:** the node itself knows both neighbours, so its `prev` neighbour is
  pointed at its `next` neighbour and the other way round. Nothing has to be searched for.

That last point is what the second link buys. In a singly linked list, removing the tail
means walking from the head to find the node before it. Here the tail's `prev` is that node:
in **Push and pop at both ends**, popping at the tail takes the same few steps as popping at
the head.

Where a neighbour is missing, `head` or `tail` moves instead. **Down to one node, then none**
shows the extreme case: removing the only node sets both to `null`.

## Cost

| Operation | Time |
|---|---|
| Add or remove at the head or the tail | O(1) |
| Insert after, or unlink, a node you already have | O(1) |
| Find a value, or reach the k-th node | O(n) |
| Remove a value | O(n) to find it, O(1) to unlink it |

The price is one more link per node, and twice as many links to keep right on every change.

## Pitfalls

- **Updating one direction only.** Forgetting a `prev` leaves a list that reads correctly
  from the head and wrongly from the tail. Test by walking both ways.
- **Order of writes when inserting.** Set the new node's two links first. After that the
  list's own links can be changed without losing anything.
- **The ends.** A node with no `prev` is the head, so `head` must move; a node with no `next`
  is the tail, so `tail` must move. The only node is both. **Remove from the middle, the head
  and the tail** exercises each case.
- **Using a node after releasing it.** In C and C++ that is undefined behaviour; in Python, C#,
  Java, Go and TypeScript the garbage collector hides the mistake.

## In practice

Use a doubly linked list when nodes must leave from the middle in constant time and you
already hold the node: the usual example is an LRU cache, where a hash map finds the node and
the list keeps the order of use. For plain sequences an array is faster, because its values
sit next to each other in memory.

`std::list`, Java's `LinkedList` and C#'s `LinkedList<T>` are doubly linked lists. C#'s hands
out its nodes (`LinkedListNode<T>`), so removing one you hold is O(1). Python's standard
library has no linked list type; `collections.deque` covers the common need of fast work at
both ends.
