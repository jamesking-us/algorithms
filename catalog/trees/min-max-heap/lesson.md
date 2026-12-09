## The idea

A binary heap finds the smallest value at once, but the largest could be at any leaf. A min-max
heap finds both. It keeps the shape of a binary heap, a complete tree stored level by level in
an array, and changes only the order rule:

- On **min levels** (depth 0, 2, 4, ...) a value is no larger than anything below it.
- On **max levels** (depth 1, 3, 5, ...) a value is no smaller than anything below it.

So the root, on a min level, is the smallest value, and the largest is one of the root's two
children (or the root itself, when it is the only value).

The row of bars is the array `items`, and above it is the tree it stands for. The bracket
`heap` covers the `size` positions in use; the rest of the capacity holds 0 and is not in the
tree. The panel shows `size` and, after a removal, the value taken as `min` or `max`.

There are three operations:

- **insert** writes the value into the next leaf and compares it once with its parent. That
  comparison decides which kind of level the value belongs to. It then climbs that kind of
  level only, comparing with its **grandparent** each time, two levels up.
- **delete_min** takes the root; **delete_max** takes the larger child of the root. In both,
  the last leaf moves into the hole and sinks.
- Sinking compares a value with all of its children and grandchildren, up to six positions, and
  swaps it with the most extreme of them.

In **Ten inserts: each new value climbs the min levels or the max levels**, watch the ninth
insert. 95 lands at position 8 under 10, which is on a min level. 95 is not smaller than 10, so
it cannot belong on the min levels: it is compared with its grandparent, 90 at position 1, and
swaps with it. The note above the picture says which way each insert goes.

## Why it works

Take a new leaf whose parent is on a min level. If the new value is smaller than its parent, it
is smaller than everything the parent rules over, so after a swap it belongs on the min levels
and need only be checked against min-level ancestors, its grandparents. If it is not smaller,
the parent is still a valid minimum for the subtree, and the value can only break a max-level
rule further up, so it climbs the max levels. The case of a parent on a max level is the mirror
image. One comparison with the parent therefore picks one chain of grandparents, and the walk
along that chain is an ordinary heap sift with a step of two.

Sinking from a min-level position is the opposite repair. The smallest value below position `i`
is among its children and grandchildren, because each of those children is on a max level and
each grandchild is again the minimum of its own subtree. If the smallest is a grandchild, the
two swap, and the value that came down may now be larger than its new parent (a max node). If
so, those two swap as well, and the sinking goes on from the grandchild's position. That extra
check is what keeps the max level in between correct.

**Take the smallest and the largest in turn** builds a heap of twelve and then alternates. The
values come out as 5, 90, 10, 80 and 15: each from one of the first three positions.

## Cost

| Operation | Time |
|---|---|
| find min, find max | O(1) |
| insert | O(log n), at most one comparison with the parent plus one per two levels |
| delete_min, delete_max | O(log n), up to seven comparisons per two levels |
| build from n values | O(n), by sifting down from the last parent, as for a binary heap |

The heap is one array and nothing else. Compared with keeping two heaps, a min-heap and a
max-heap with links between them, it uses half the memory and needs no cross-references. It
pays with more comparisons per level when sinking: the Operations panel for **Take the smallest
and the largest in turn** shows 56 comparisons for twelve inserts and five removals.

**Rising values all climb the max levels** is the worst case for inserts: every new value is
the largest so far and climbs to position 1 or 2.

## Pitfalls

- **Which level is which.** The level is the depth, `floor(log2(i + 1))`; its parity decides
  min or max. Computing it from the wrong index base (positions from 1 instead of 0) swaps the
  two kinds of level.
- **Climbing by parents.** After the first comparison the value must move by grandparents.
  Moving by parents compares it with the other kind of level and breaks the order.
- **Forgetting the second check when sinking.** After a swap with a grandchild, the value may
  be on the wrong side of its new parent. Leave out that check and the heap is wrong only for
  some inputs, which makes the bug hard to find.
- **The largest when there are one or two values.** With one value the largest is the root;
  with two it is position 1, and position 2 does not exist. **One, two or no values: where the
  largest is, and when the heap refuses** shows both, an empty heap refusing both removals, and
  a full heap of three refusing an insert.

## In practice

A min-max heap is a double-ended priority queue: useful when a bounded buffer must drop its
worst entry and also serve its best one, as in some search algorithms (beam search with a fixed
width) and in external sorting with replacement selection. It was introduced by Atkinson, Sack,
Santoro and Strothotte in 1986.

Most standard libraries have no min-max heap. The usual substitutes are a balanced search tree
(`std::multiset`, Java's `TreeMap`, .NET's `SortedSet`), which gives both ends in O(log n) and
more besides, or two binary heaps with lazy deletion. The min-max heap wins when memory and
constant factors matter, since it keeps the flat array of a binary heap.
