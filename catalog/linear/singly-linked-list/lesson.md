## The idea

An array keeps its values side by side in one block of memory. A linked list keeps each
value in its own **node**, and each node holds a link to the next one. The list itself only
remembers where the first node is (the **head**); this one also remembers the last (the
**tail**).

On screen each box is a node and each arrow is a link. The last node's link points to
`null`, meaning "nothing follows". The small labels under the boxes are the variables the
code is holding at that moment: `head`, `tail`, and `cur` while it walks.

## Why it works

Every operation is a small, local change to links:

- **Add at the head:** make the new node point to the old head, then move `head`.
- **Add at the tail:** make the old tail point to the new node, then move `tail`.
- **Insert after a node:** point the new node at that node's successor, then point that node
  at the new one. Watch **Insert in the middle**: the new node hangs above the row until the
  second link is made.
- **Remove:** point the node before it at the node after it. Nothing links to the removed
  node any more, so it can be released.

No other node moves. That is the whole advantage over an array, where inserting in the
middle shifts everything after it.

**Reverse in place** shows how far this goes: walking once with three variables and turning
each link around reverses the list without creating or moving a single node.

## Cost

| Operation | Time |
|---|---|
| Add at the head or tail | O(1) |
| Insert after a node you already have | O(1) |
| Find a value, or reach the k-th node | O(n) |
| Remove a value | O(n) to find it, O(1) to unlink it |

There is no way to jump to the middle: reaching a node means following links from the head.
Each node also costs memory for its link.

## Pitfalls

- **Order of the two writes when inserting.** Link the new node to the rest of the list
  first. Done the other way round, the rest of the list is lost.
- **Forgetting the ends.** Removing the head must move `head`; removing the tail must move
  `tail`; removing the only node must clear both. **Remove** exercises each case.
- **Removing needs the node before.** A singly linked list cannot go backwards, so the walk
  has to keep `prev` one step behind `cur`.
- **Using a node after releasing it.** In C++ that is undefined behaviour; in the other
  three languages the garbage collector hides the mistake.

## In practice

Linked lists are rarely the fastest choice for plain sequences: arrays are much kinder to
the processor's cache. They earn their place where nodes must be spliced in and out in
constant time, as in LRU caches, free lists inside memory allocators, hash table buckets
and the adjacency lists of graphs. `std::forward_list` is a singly linked list;
`std::list`, Java's `LinkedList` and C#'s `LinkedList<T>` are doubly linked.
