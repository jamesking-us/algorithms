## The idea

A d-ary heap is a binary heap in which every node has `d` children instead of two. It
lives in an array in the same way: the root is in slot 0, the children of slot `i` are
slots `d·i + 1` to `d·i + d`, and the parent of slot `i` is slot `(i − 1) div d`. The heap
rule is unchanged: no child is smaller than its parent, so the smallest value is in slot 0.

On screen, the bars are the array and the drawing under them is the same heap as a tree.
Each tree node carries a note with its slot, `[0]`, `[1]`, …, so you can match a node to
its bar. The variables show `d`, the size and the number of levels of the tree.

Both operations are those of the binary heap, with `d` in place of 2:

- **Insert** puts the new value in the first free slot and *sifts it up*: while it is
  smaller than its parent, swap the two. One comparison per level.
- **Extract-min** takes slot 0, moves the last value into it, and *sifts it down*: find
  the smallest of the node's children, and if that child is smaller than the node, swap
  them. The range `children` marks the block of `d` slots being searched; finding their
  minimum and comparing it with the parent costs up to `d` comparisons per level.
- **Heapify** builds a heap from an unordered array by sifting down every parent, from
  the last one back to the root.

## Why it works

Sift-up and sift-down are the binary-heap arguments word for word. Sifting up swaps a
value with a larger parent, so the order holds everywhere except, possibly, between the
moving value and its new parent; the loop stops when that pair is in order too. Sifting
down swaps a value with the smallest of its children, so that child, now the parent, is
no larger than any of its siblings, and the only possible fault moves one level down.

The index formulas work because the array lists the tree level by level: level `k` holds
`d^k` slots, and the children of consecutive parents are consecutive blocks of `d`.

## Cost

A d-ary heap of `n` values has about `log_d n` levels, so the tree gets shallower as `d`
grows. The two operations pull in opposite directions:

- Insert does one comparison per level: `O(log_d n)`, cheaper for larger `d`.
- Extract-min does up to `d` comparisons per level: `O(d · log_d n)`, more expensive for
  larger `d`.
- Heapify is `O(n)` for any fixed `d`.

The inputs come in pairs that run the same work with two values of `d`; watch the
comparison counter.

- **d = 3: thirteen inserts in falling order, each rising to the root.** Every new value
  is the smallest so far, so it climbs all the way to slot 0. Thirteen values fill exactly
  three levels (1 + 3 + 9), and the inserts take 21 comparisons and 21 swaps.
- **d = 2, a binary heap: the same thirteen inserts, one level deeper.** The binary heap
  needs four levels for the same values, and the same inserts take 28 comparisons.
- **d = 4: heapify sixteen values, then take the three smallest.** Sixteen values fit in
  three levels. Heapify takes 19 comparisons, and each extraction takes 8: two levels of
  four children each.
- **d = 2: the same sixteen values and three extractions in a binary heap.** The binary
  heap has five levels. Heapify takes 23 comparisons and each extraction 6: three levels
  of two. Here the deeper tree is cheaper, which is the trade-off in miniature.

## Pitfalls

- **Off-by-one in the index formulas.** With the root in slot 0 the children start at
  `d·i + 1`, not `d·i`; writing `d·i` makes slot 0 its own child.
- **The last block of children can be short.** Sift-down must stop at the end of the heap,
  not at `d·i + d`.
- **Comparing the parent too early.** Sift-down must find the smallest child first and
  only then compare it with the parent; swapping with the first smaller child it meets
  breaks the order among the siblings.
- **Equal keys.** Sift-up stops at a parent that is equal, and sift-down picks the first
  of equal children; any fixed rule works, but it must be consistent.

## In practice

A 4-ary heap is a common replacement for a binary heap: it has half the levels, and the
four children of a node are next to each other in memory, often in one cache line, so the
extra comparisons cost little. In Dijkstra's and Prim's algorithms, which do many more
decrease-keys (sift-ups) than extract-mins, choosing `d` close to the average degree
`m / n` gives `O(m log_{m/n} n)` time with a plain array. Larger `d` also helps when the
heap lives on disk, where reading a whole block of children costs one access.
