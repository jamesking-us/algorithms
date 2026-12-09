## The idea

Plain quicksort splits a range into "smaller than the pivot" and "the rest", so values equal
to the pivot are sorted again and again. Three-way quicksort splits into three parts:
smaller, **equal**, larger. The whole equal part is final at once, and only the other two
are sorted further.

The pivot is the first value of the range. The bracket labelled `pivot block` marks the
values found equal to it so far. Each step looks at the value just right of the block:

- smaller: swap it with the first value of the block, so the block slides one step right;
- larger: swap it with the last value not yet examined, and look at what came back;
- equal: the block grows by one.

When nothing is left to examine, the whole block turns green.

## Why it works

During the loop the range is always in four parts:

- `a[lo..lt-1]` is smaller than the pivot;
- `a[lt..i-1]` is equal to the pivot;
- `a[i..gt]` has not been examined;
- `a[gt+1..hi]` is larger than the pivot.

Each step keeps this true and shrinks the unexamined part by one. When it is empty, the
equal block sits between everything smaller and everything larger, which is where it stays.

## Cost

Each value is tested against the pivot once per partition. The code asks up to two questions,
"is it smaller?" and then "is it larger?", and the Operations panel counts both. A language
with a three-way comparison needs only one.

Every partition removes one distinct value from play, so with `d` distinct values the
recursion is at most `d` deep and the total work is at most about `n × d`: linear when `d`
is small. Choose **All values equal**: one pass and the sort is over. Then compare **Few
distinct values** with the same input in the Quicksort topic: 7 calls instead of 27, and 15
swaps instead of 28.

With distinct values it behaves like quicksort, bad cases included. Choose **Reversed**:
every pivot is the largest value left, and the call stack grows 12 deep.

## Pitfalls

- **Advancing `i` after a swap with `gt`.** The value that came back from the far end has
  not been examined yet. After a swap with `lt` it has, so there `i` does advance.
- **Expecting it to fix bad pivots.** It fixes duplicates only. Use a random pivot or the
  median of three as well.
- **Using it when values are distinct.** It then does more swaps than two-way partitioning
  for no gain: 53 on **Random, 16 values**, against 40 for the same input in the Quicksort
  topic.
- **It is not stable.**

## In practice

The partition is Dijkstra's solution to his "Dutch national flag" problem. Bentley and
McIlroy built a faster three-way partition into the `qsort` they described in 1993, which
several C libraries adopted. The same idea applied to one character at a time gives
three-way radix quicksort, a standard way to sort strings.
