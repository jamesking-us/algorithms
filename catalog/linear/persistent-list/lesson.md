## The idea

An ordinary linked list is updated in place: change a node and every holder of the list sees
the change. A **persistent** list never changes a node once it is part of a version. An update
makes a new version instead, and every old version stays exactly as it was and can still be
read.

Copying the whole list for every update would do that, at O(n) cost per update. **Path copying**
copies only what must change. To change position i, copy the i nodes in front of it, make the
new node, and link it to the rest of the old list, which the two versions then **share**. A
version is nothing but the node it starts at.

On screen each version's first node is tagged with its name, **v0**, **v1** and so on (a node
that starts two versions carries both names), and the lists hang downwards from there, linked
by **rest**. New copies are marked as such and the first shared
node is marked **Shared**; the Variables panel spells out each version's values. In **Change
one value**, v1 sets position 2 of `1 2 3 4 5` to 9: it copies 1 and 2, makes 9, and points 9
at the old 4. Three nodes are new; 4 and 5 now belong to both versions. Then v2 changes
position 0 of v1, and copies nothing but the new first node.

## Why it works

The rule that makes sharing safe is that **no node is ever modified after it is linked into a
version**. A node's value and its link are fixed for life. So if two versions reach the same
node, they will see the same suffix forever, and sharing it is indistinguishable from having
two copies.

An update must create new nodes for everything whose *link* would change. The node at position
i − 1 must point somewhere new, so it is copied; then the node at i − 2 must point to that copy,
so it is copied too, and so on back to the front. That is the path. Nothing after the change
needs a new link, so all of it is shared.

- **Work at the front: nothing is copied.** Pushing onto the front of v0 makes one node that
  points at v0's first node; the whole of v0 is shared. Popping the front of v1 copies nothing:
  v3 is simply v1's second node, which is v0's first.
- **Insert and remove** copy the nodes before the change and then link past it. In **Insert and
  remove**, v2 removes 30 from v1 by copying v1's first three nodes and pointing the last copy at
  40, a node from v0 that v0, v1 and v2 now all share. Removing the last node of v0 copies
  every node before it and shares nothing.
- **Any version can be updated.** In **Any version can be updated**, v2 and v3 both put 6 at
  position 1, one starting from v0 and one from v1, and so end in different shared tails.
  Versions form a tree, not a line.

## Cost

| Operation | Time | New nodes |
|---|---|---|
| Push or pop at the front | O(1) | 1 or 0 |
| Set, insert or remove at position i | O(i) | i + 1, i + 1, i |
| Read position i of any version | O(i) | 0 |
| Keep a version | O(1) | 0 |

The total space is the number of nodes ever made, minus whatever the garbage collector can
reclaim once no version reaches them. Updates near the front are cheap; updates near the back
copy nearly everything, which is why persistent sequences that need fast access everywhere use
trees instead of lists.

## Pitfalls

- **Changing a shared node.** Setting a value or a link in place, even "just this once",
  silently changes every version that shares it. The whole design rests on never doing it.
- **Copying the suffix too.** Only the nodes before the change need copying; copying after it
  wastes the sharing that makes persistence cheap.
- **Treating the version number as an index into one list.** A version is a first node; versions
  may share none, some or all of their nodes, and two versions with equal values may be
  different nodes.
- **Expecting the back to be cheap.** Appending to a persistent singly linked list copies the
  entire list.
- **Manual memory management.** With sharing, no version owns its nodes; freeing them needs
  reference counting or a garbage collector.

## In practice

This is how lists work in functional languages. A Lisp or Scheme cons list, a Haskell or OCaml
list and a Scala `List` are all immutable singly linked lists: `x :: xs` is the O(1) push that
shares all of `xs`, and updating the middle copies the path. Clojure's vectors and maps, Scala's
`Vector` and the immutable collections of many other libraries use the same path-copying idea
on wide trees, so that any position is only a few levels down. Persistence makes undo,
snapshots, backtracking search and sharing data between threads cheap and safe, because an old
version can simply be kept.
