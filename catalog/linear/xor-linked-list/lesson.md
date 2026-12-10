## The idea

A doubly linked list gives every node two links, `prev` and `next`. An **XOR linked list**
keeps one number instead: the two addresses combined with exclusive or,

    link = prev xor next

and still lets you walk the list in both directions. The trick is that xor undoes itself:
`a xor a = 0` and `x xor 0 = x`. So if you know where you came from, you can take it back out
of the link and what is left is where you are going:

    next = prev xor link

On screen there is no picture of arrows, because the structure has none. The table **memory**
is a row of numbered cells, addresses 1 to 8, each with a value and a link. Address 0 stands
for "no node", which is why the first node's link is simply the address of the second, and the
last node's link the address of the one before it. The Variables panel shows **head** and
**tail**, the only two addresses the list keeps.

In **Build from both ends, then walk forward and backward** the nodes land at scattered
addresses, as they would in a real heap: 5 at 3, 12 at 5, 7 at 2, 31 at 7 and 18 at 8. The node
holding 7 sits between addresses 5 and 7, so its link is `0101 xor 0111 = 0010`, which is 2.
The forward walk starts at the head with `prev = 0`; at each node the **next** line in the
Variables panel shows the xor that finds the following address.

## Why it works

The invariant is that every link equals the xor of its node's two neighbours, with 0 for a
missing one. A walk keeps two addresses, `prev` and `cur`. Since `link(cur) = prev xor next`,
xoring with `prev` gives `next` exactly. Then `(prev, cur)` becomes `(cur, next)` and the same
step repeats. Starting at the tail with `prev = 0` walks the same nodes the other way, as the
backward walk shows: nothing about the representation prefers one direction.

The same identity keeps the invariant true when the list changes. Pushing a node after the
tail: the new node's link is `tail xor 0`, and the old tail, whose link was `before xor 0`,
must now name the new node instead of 0. Xoring out the old neighbour and xoring in the new one
does it without knowing `before`: the **relink** line shows `link xor 0 xor new`. Popping is
the same in reverse, `link xor old xor 0`. In **Remove from both ends** watch address 4 be
freed and then reused by the next push.

**One address is not enough to start.** In **One address is not enough to start a walk**, the
node at address 2 has link `0010`. That is one equation in two unknowns: `0000 xor 0010`,
`0001 xor 0011`, `0100 xor 0110` and `0101 xor 0111` all give it. Only with a second address
can the walk begin: given the pair (5, 2) it goes on to 7 and 8; given (7, 2) it goes back to 5
and 3. An iterator into an XOR list must therefore hold two adjacent addresses, not one.

## Cost

| Operation | Time | Extra space |
|---|---|---|
| Push or pop at either end | O(1) | |
| Walk the list, either way | O(n) | |
| Find, insert or remove next to a known pair | O(1) once the pair is known | |
| Links | | one word per node instead of two |

The saving is one pointer per node, nothing else. Every operation does the same work as in an
ordinary doubly linked list, plus an xor or two.

## Pitfalls

- **Starting a walk from a single node.** Without its neighbour's address the link cannot be
  decoded. Iterators, and any "remove this node" operation, need the pair.
- **Forgetting to update the neighbour.** A push or pop changes two links: the new or removed
  node's, and the one beside it, by xoring out the old neighbour and xoring in the new.
- **Garbage collectors and pointer checkers.** An xored address is not a pointer to anything, so
  a tracing collector cannot see the nodes and frees them; tools that check pointers flag them.
  In C and C++, xoring pointers means converting them to integers (`uintptr_t`), which is
  outside what the language guarantees about pointers.
- **A wrong pair gives nonsense, not an error.** Walking from two nodes that are not neighbours
  computes addresses that hold no node, or the wrong ones; this implementation stops when it
  lands on a free address.

## In practice

XOR lists are a classic of memory-tight systems programming and of interview puzzles, and
rarely the right choice today. Memory is cheaper than the confusion they cause: debuggers cannot
follow them, garbage-collected languages cannot hold them at all, and sanitizers reject them.
The same xor idea is still useful elsewhere: swapping without a temporary, the "xor of all
elements" trick for finding a missing number, and parity in RAID 5, where one block stores the
xor of the others so that any one lost block can be rebuilt from the rest.
