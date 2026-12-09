## The idea

A traversal visits every node of a tree exactly once. The only question is in what order.

Three of the four standard orders come from the same recursive function. It handles a node
by doing three things: visit the node itself, traverse its left subtree, traverse its right
subtree. The orders differ only in where the visit comes:

- **Pre-order:** the node, then left, then right.
- **In-order:** left, then the node, then right.
- **Post-order:** left, then right, then the node.

The fourth, **level order**, is not recursive. It goes down the tree one level at a time,
each level from left to right, and uses a queue to remember which nodes come next.

The first four inputs run the four orders on the same tree, so the `order` list at the end
can be compared directly. In the recursive orders a node changes colour twice: once when
the call for it starts, and again when its value is written to `order`. In pre-order the
two happen together. In in-order a node waits, started but not yet visited, while its whole
left subtree is done. In post-order it waits for both subtrees. The call stack panel shows
which calls are still in progress. In level order the first colour means that the node has
joined the queue.

## Why it works

For the recursive orders the invariant is about one call: **a call on a node returns only
after every node in that node's subtree has been visited exactly once, and it visits nothing
outside that subtree.** An empty subtree needs nothing, so the call returns at once. For any
other node the call visits the node once and makes one call for each child, and if each of
those keeps the promise for its own subtree, the three parts together cover the node's
subtree exactly. The call on the root therefore visits the whole tree.

Level order keeps a different invariant: **the queue holds the nodes that have been
discovered but not visited, in the order they will be visited.** A node's children join the
back of the queue when the node is visited. The nodes of one level leave the queue from left
to right, so their children join from left to right, behind everything that is left of the
current level. Each level therefore comes out complete before the next one starts.

The picture gives every node its own column, so **In-order** visits the nodes from left to
right across the screen. This tree happens to be a binary search tree, which is why the
in-order output is sorted.

## Cost

Every node is visited once and every link is followed once, so all four orders take O(n)
time. They differ in the memory they need while running:

- The recursive orders need one call stack frame per level of the tree: O(log n) for a
  balanced tree, O(n) for a degenerate one. **In-order on a one-sided tree** stacks up five
  calls before it writes the first value.
- Level order needs the queue, which can hold the nodes of two neighbouring levels at once:
  about half of all nodes in a full tree, but a single node in the one-sided tree.

So each kind is cheap exactly where the other is expensive.

## Pitfalls

- **Stopping at leaves instead of at empty subtrees.** The recursion ends when there is no
  node. A version that only checks "is this a leaf?" breaks on a node with one child.
- **Recursion depth.** On a very deep tree the recursive versions can overflow the call
  stack. They can be rewritten with an explicit stack.
- **A stack in place of the queue** turns level order into a depth-first order.
- **A slow queue.** Removing the first element of a plain array (a Python `list`, a C++
  `vector`) shifts all the others. Use a real queue.
- **In-order needs exactly two sides.** Pre-order, post-order and level order work for
  nodes with any number of children; "between the left and the right subtree" does not.

## In practice

- In-order on a binary search tree lists the keys in sorted order.
- Pre-order handles a parent before its children: copying a tree, or printing an outline
  with each heading above its contents.
- Post-order handles children before their parent: releasing a tree node by node, adding up
  the sizes of folders, evaluating an expression tree. The post-order of an expression tree
  is the expression in reverse Polish notation.
- Level order is breadth-first search on a tree: it reaches the nodes nearest the root first.
