## The idea

A binary heap keeps a collection of values so that the smallest can be read at once and
removed quickly, without keeping the whole collection sorted. It is a binary tree with two
properties:

- **Shape.** The tree is complete: every level is full except perhaps the last, which fills
  from the left. A tree of that shape needs no pointers. Laid out level by level in an
  array, the children of position `i` are at `2i+1` and `2i+2`, and its parent is at
  `(i-1)/2`, rounded down.
- **Order.** No value is smaller than its parent. So the smallest value is at the root,
  position 0. This is a **min-heap**; turn the comparison round and it is a max-heap.

The same values are drawn twice. The row of bars is the array `items` as it is stored, and
above it is the tree that the row stands for, with each position's number beside it. The
bracket labelled `heap` covers the `size` positions in use. The rest of the capacity holds
0, is dimmed, and is not in the tree.

There are three operations:

- **insert** writes the new value into the next free position, which is the next leaf, and
  lets it rise: `sift_up` swaps it with its parent for as long as it is the smaller.
- **extract_min** takes the root. The last leaf moves into its place, the heap shrinks by
  one, and the moved value sinks: `sift_down` swaps it with its smaller child for as long as
  a child is smaller.
- **peek** reads position 0.

In **Insert seven values, then take the three smallest**, 10 and 5 each climb two levels to
the root, while 55 stays where it lands. The three extractions then hand back 5, 10 and 25,
in rising order.

## Why it works

The order property only relates a value to its parent, so a repair only ever has one place
to look.

`sift_up` starts with one value that may be smaller than its parent. Swapping the two puts
that pair right. The value that came down was already no larger than the other child, so
nothing else at that level is disturbed, and the only pair that can still be wrong is one
level higher. The walk ends at the root or at a parent that is not larger.

`sift_down` is the mirror image: one value may be larger than its children. It swaps with
the **smaller** child, which is then a valid parent for both, and the doubt moves one level
down.

A complete tree of `n` values has about `log₂ n` levels, and each repair follows a single
path, so neither can take more steps than that.

Notice what a heap does not promise. The bars are not in order, and two siblings can be
either way round. Only the paths from the root downwards are sorted. That weaker promise is
what makes the heap cheap to maintain.

**Build from 15 values in falling order (Floyd's heapify)** starts from a full, unordered
array. Every leaf is already a heap of one value. The build sifts down each parent, from the
last one back to the root, so that when a position's turn comes both subtrees below it are
heaps, which is exactly what `sift_down` needs.

## Cost

| Operation | Time |
|---|---|
| peek | O(1) |
| insert | O(log n); O(1) on average for values in random order |
| extract_min | O(log n) |
| Build from n values | O(n) |
| Find some other value | O(n) |

An insert makes at most one comparison per level, an extraction at most two.

Compare the two ways of building, on the same 15 values. Falling order is the worst case
for both, because every value has to travel as far as it can. The Operations panel gives the
totals: **The same 15 values, one insert at a time** makes 34 comparisons and 34 swaps;
heapify makes 22 comparisons and 11 swaps.

The difference grows with `n`. When values are inserted one at a time, half of them arrive
when the tree is at its full height and may climb all of it: `O(n log n)`. Heapify moves
values **down** instead. Half the positions are leaves and do not move at all, a quarter can
sink one level, an eighth two levels, and so on. That sum is less than `n`, so the build is
`O(n)`.

The heap needs no memory beyond its array.

## Pitfalls

- **Index arithmetic.** With positions from 0 the children are `2i+1` and `2i+2`. The
  textbook `2i` and `2i+1` are for positions that start at 1.
- **Reading past the heap.** Compare against `size`, not the capacity, and check that the
  right child exists before looking at it. Slots beyond `size` hold leftovers; here they are
  reset to 0 so that the picture is clear.
- **Swapping with the wrong child.** In a min-heap it must be the smaller one, or the larger
  child ends up as the parent of the smaller.
- **Building forwards.** Sifting down from the root to the last parent does not produce a
  heap. The loop must run backwards.
- **Expecting order.** A heap finds the smallest value. It cannot list the values in order
  without removing them, and it cannot find an arbitrary value without looking at all of
  them.
- **A full or empty heap.** In **A full heap refuses an insert, an empty one has no smallest
  value** the capacity is three. Library heaps grow instead of refusing, by doubling the
  array.

## In practice

The heap is the usual way to build a priority queue, which is the next topic, and the engine
of heapsort. It is also the standard answer to "the k largest of a stream": keep a min-heap
of `k` values and replace its root whenever a larger value arrives.

Python's `heapq` is a set of functions over a plain list (`heappush`, `heappop`, `heapify`),
and C++ has the same idea in `std::push_heap`, `std::pop_heap` and `std::make_heap`. Java's
`PriorityQueue` is a binary heap in an array. .NET's `PriorityQueue<TElement, TPriority>`
gives each node four children instead of two: the tree is half as deep and a node's children
sit together in memory, which suits modern caches.
