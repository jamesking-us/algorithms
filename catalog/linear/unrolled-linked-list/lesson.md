## The idea

A linked list pays for every value with a node: a separate allocation, a pointer, and, when
walking it, a likely cache miss. An array has none of that overhead but must shift
everything to insert in the middle. An **unrolled linked list** sits between the two: it is
a linked list whose nodes each hold a small array of up to b values.

On screen each box is one node. The number in it is its count, how many values it holds,
which is all a search reads to skip past it; the values themselves are written above it, in
order. Arrows are the `next` links and `head` marks the first node. `cur` shows the node a search has reached, `index` the
position still to be found, and `size` the number of values in the list.

## Why it works

The list keeps one rule: every node holds at most b values, and every node except the last
holds at least b / 2. Reading the nodes in order, and the values in each, gives the list.

- **Find a position.** Walk from `head`; if the position is past this node's values, subtract
  their count and go on. Whole nodes are skipped without reading a single value. In **Finding a
  position: skip whole nodes by their counts**, position 8 skips three nodes of two values
  each, and `index` drops from 8 to 2 before one value is read.
- **Insert.** Find the node, and put the value into its array, shifting at most b − 1 values.
  If the node is already full, **split** it first: a new node after it takes the upper half of
  its values. Then insert into whichever half the position falls in. In **Appending: a full node
  splits in half**, the fifth value finds the first node full: `[3, 8, 1, 6]` becomes `[3, 8]`
  and `[1, 6]`, and 9 joins the new node. **Inserting into full nodes in the middle** splits two
  nodes that have neighbours: only the full node and the new one change, and the rest of the
  list is untouched.
- **Delete.** Remove the value from its node. If that leaves the node with fewer than b / 2
  values and there is a next node, either **borrow** one value from the next node, if it can
  spare one, or else **merge**: move all of the next node's values into this one and free the
  next node. Together they fit, because one has fewer than b / 2 values and the other at most
  b / 2. In **Deleting: borrow from the next node, merge with it, free an empty one**, the first
  two deletions borrow from the big last node; the third leaves the first node with one value,
  and the next node, with only two, has none to spare, so the two merge. At the end the last
  node runs empty and is unlinked.

The half-full rule is what guarantees the cost: with n values there are at most about 2n / b
nodes to walk past.

## Cost

| Operation | Time |
|---|---|
| Find a position | O(n / b) nodes, then O(1) inside |
| Insert or delete, once found | O(b) to shift inside the node, plus O(b) for a split or merge |
| Visit every value in order | O(n), with few cache misses |

Space is n values plus about n / b nodes, each with a link and a count: much less overhead per
value than a plain linked list, at the cost of up to half of each node being empty. With b
around √n, both the walk and the shift are O(√n).

## Pitfalls

- **Splitting evenly when appending.** Here every split is in half, so a list built by
  appending, as in **Appending: a full node splits in half**, ends with nodes only half full.
  Implementations that expect appends start a new node at the end instead of splitting the last.
- **Forgetting the last node.** It may hold fewer than b / 2 values, and when it runs empty it
  must be unlinked from the node before it, or from `head`.
- **Merging into an overfull node.** Merge only when both together fit in one node; otherwise
  borrow.
- **Choosing b badly.** Too small and it is an ordinary linked list; too large and every insert
  shifts a long array. A node that fills one or two cache lines is the usual choice.

## In practice

The idea is common under other names. Text editors and file systems keep text and file
blocks in chains of fixed-size blocks. Linux's `seq_file` and many logging libraries buffer
output in linked lists of pages. Python's `collections.deque` is a doubly linked list of
blocks of 64 slots, and C++'s `std::deque` keeps a table of fixed-size blocks. A B+ tree is
in a sense an unrolled linked list of leaves with an index on top, so that finding a position
is O(log n) instead of O(n / b).
