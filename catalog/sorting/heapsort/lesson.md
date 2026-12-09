## The idea

Read the array as a binary tree laid out level by level: the children of position `i` are
positions `2i+1` and `2i+2`. The tree is a **max-heap** when no child is larger than its
parent. The largest value is then at position 0.

Heapsort has two phases. First it rearranges the array into a max-heap. Then it repeats one
step: swap the largest value with the last value of the heap, where it turns green; shrink
the heap by one; and let the value that landed at position 0 sink until the heap is repaired.

The same values are drawn twice. The row of bars is the array as it is stored. Above it is
the tree that the heap part of the row stands for, with each position's number beside it.
Every comparison is between a parent and a child, or between two children, and every swap
moves a value one level. The bracket labelled `heap` shrinks as the green part grows from
the right, and each value that turns green leaves the tree.

## Why it works

`sift_down` assumes that both subtrees below `i` are heaps and only `a[i]` may be too small.
Swapping it with its larger child repairs position `i` and moves the problem one level
down, where the same step applies.

Building works from the last parent back to the root, so the subtrees below each position
are already heaps when its turn comes.

In the second phase, the heap is `a[0..end]` and everything after it is final: those are the
largest values, in order. Taking the heap's largest value and placing it just before them
keeps that true.

## Cost

Sinking one value costs at most two comparisons per level, and the tree has about `log₂ n`
levels, so the second phase makes at most about `2 n log₂ n` comparisons. Building the heap
is cheaper than it looks: most positions are near the bottom and sink only a level or two,
and the whole phase is `O(n)`.

The order of the input makes little difference. **Reversed** is already a heap, so the first
phase swaps nothing, but the second phase still has all its work to do. The one easy input
is **All values equal**: nothing ever sinks, and the sort finishes in linear time.

It needs no second array and no recursion.

## Pitfalls

- **Child positions.** With positions starting at 0 the children are `2i+1` and `2i+2`. The
  textbook `2i` and `2i+1` are for positions starting at 1.
- **Comparing with the wrong child.** Swap with the larger one, and check that the right
  child exists before looking at it.
- **Building from the root forwards.** `sift_down` needs heaps below it, so the build loop
  must run backwards.
- **It is not stable**, and it jumps around the array, which caches dislike. On most inputs
  a good quicksort is faster.

## In practice

Heapsort is the safety net. Introsort, behind C++ `std::sort` and .NET `Array.Sort`, starts
as quicksort and switches to heapsort when the recursion gets too deep, which caps the worst
case at `O(n log n)`. The Linux kernel's general-purpose `sort()` is a heapsort for the same
reasons: a guaranteed bound and no extra memory. The heap itself is the usual way to build a
priority queue, as in Dijkstra's algorithm.
