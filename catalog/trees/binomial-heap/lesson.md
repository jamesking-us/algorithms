## The idea

A binomial heap is a min-heap that can also be merged with another heap quickly. It is a
list of trees of a special shape, the binomial trees:

- `B0` is a single node.
- `Bk` is two copies of `B(k−1)`, the root of one made a child of the root of the other.

So `Bk` has exactly `2^k` nodes and its root has `k` children, which are `B(k−1)`, …,
`B1`, `B0`. Every tree is heap-ordered, so no child is smaller than its parent, and the
heap keeps at most one tree of each size.

That last rule ties the heap to binary numbers. A heap of `n` values has a tree `Bk`
exactly when bit `k` of `n` is 1. Eleven values, `1011` in binary, are a `B3`, a `B1` and a
`B0`. The variables show the size of each heap and the same number in binary.

On screen, the roots hang below the heap's head node, `H`, from the smallest tree on the
left to the largest on the right, and each root is labelled with its tree's name. The
smallest value in the heap is always one of the roots.

Every operation is built on **union**, which adds two heaps the way binary numbers are
added:

1. Merge the two root lists into one, in order of degree.
2. Walk the list with the pointer `x`. Where two neighbouring trees have the same degree,
   link them: the root with the larger key becomes the first child of the other, and the
   two `Bk` trees become one `B(k+1)`. That tree is the carry. If three trees of one degree
   meet, which happens when a carry arrives at a place where both heaps had a tree, the
   first is kept and the other two are linked.

**Insert** makes a one-node heap and adds it. **Extract-min** finds the smallest root with
the `min` pointer, removes it, and adds its children back: they are themselves a heap,
drawn for a moment under a second head, `H'`.

## Why it works

Linking two heap-ordered `Bk` trees with the smaller root on top gives a heap-ordered
`B(k+1)`: the new child's keys are all at least its own root's key, which is at least the
new root's key. So union never breaks the order, and after it no degree occurs twice,
exactly as no binary digit can be 2 after an addition is carried.

The children of a `Bk` root are one tree each of degree `k−1` down to 0, which is a valid
heap of `2^k − 1` values. That is why extract-min can hand them straight to union.

## Cost

A heap of `n` values has at most `⌊log₂ n⌋ + 1` trees. Union walks both root lists once
and does at most one link per tree, so union, insert and extract-min all take
`O(log n)` in the worst case, and finding the minimum by scanning the roots is `O(log n)`
too. Insertion is `O(1)` amortised, for the same reason that counting up in binary flips
two bits per step on average.

- **Insert into a heap of 7: the carry runs all the way** inserts seven values one by one,
  then adds 12. Seven is `111`, so the new `B0` meets the `B0`, the carry meets the `B1`, and
  the next carry meets the `B2`: three links in a row leave a single `B3`, with 8 at its
  root. In binary, `111 + 1 = 1000`.
- **Extract the minimum twice** builds a heap of 11, `1011`. 5 is the root of the `B3`, so
  removing it releases a `B2`, a `B1` and a `B0`, which are added back to the other two
  trees. The heap drops to 10, `1010`, then to 9, `1001`, after 9 is taken out too.
- **Union of a heap of 5 and a heap of 7** builds `H1` from five values and `H2` from seven,
  then adds them: `101 + 111 = 1100`. The `B0` trees link, the carry meets `H2`'s `B1`, and
  three `B2` trees meet, so two of them are linked and one is kept. Extract-min then takes
  7 from the twelve values.

## Pitfalls

- **Linking the wrong way round.** The root with the larger key must go under the other;
  the notes say "with the smaller key on top" each time.
- **Three trees of one degree.** After a carry, the merged list can hold three trees of the
  same degree in a row. Linking the first two would leave the new tree behind the third,
  out of order. Keep the first and link the second and third.
- **Children in the wrong order.** A root keeps its children from the largest tree to the
  smallest. Before they are added back they must be reversed, so that they are in
  increasing degree like any root list.
- **Equal keys.** Ties must be broken the same way every time; here the tree already in
  front stays on top.

## In practice

Binomial heaps are mainly taught as the step between binary heaps and Fibonacci heaps, and
as an example of a data structure that mirrors a number system. Their merge in
`O(log n)` matters for priority queues that are joined, such as in some schedulers and in
functional languages, where a persistent binomial heap is a standard example. For a single
queue that is never merged, an array-based binary heap is simpler and faster in practice,
and most libraries use one.
