## The idea

A priority queue is defined by what it does, not by how it is built. Items go in, each with
a priority, and the item that comes out is always the one whose priority comes first: the
highest, or the lowest, whichever was chosen when the queue was made. An ordinary queue
serves in order of arrival; this one serves in order of importance.

The interface is small:

- `push(item, priority)` adds an item.
- `pop()` removes and returns the item that is first.
- `peek()` returns it and leaves it in the queue.
- `change_priority(item, priority)` gives a waiting item a new priority.

This queue is built on a binary heap, the subject of the previous topic. The array
`priority` is drawn as a row of bars and, above it, as the tree the row stands for; the
root is the next to leave. Items are numbered from 0 in the order they are pushed, like
tickets. Beside each priority the code keeps the item it belongs to (`item_at`, not drawn).
The second row, `position`, is indexed by item: `position[3] = 0` says that item 3 is at
the root, and `-1` that the item is not in the queue. The Variables panel shows what `peek`
and `pop` returned.

The inputs are three familiar uses:

- **Hospital triage: the most urgent patient first.** Patients arrive with urgency 3, 5, 2
  and 8, and item 3, the 8, is seen first. Later item 2, who came in with urgency 2, gets
  worse: `change_priority(2, 9)` lifts it to the root and it is seen next. Item 4 improves
  from 6 to 1 and sinks to the bottom.
- **Job scheduler: the earliest start time first.** Here the lowest priority is first. The
  `peek` tells the scheduler how long it may sleep: until time 10. Job 5 is brought forward
  from 60 to 15 and rises two levels to the root; job 3 is postponed from 20 to 65 and sinks.
- **Merge three sorted lists by always taking the smallest head.** The lists are drawn end
  to end in one row, each over its own bracket. The queue never holds more than one value
  from each list, its current head, marked *Being examined*. `pop` gives the smallest value
  that remains anywhere; it joins `merged` and is marked *Answer*, and the next value of the
  same list is pushed. The item number is the list number, which is how the code knows where
  the next value comes from.

## Why it works

The promise is that `pop` returns an item which no waiting item comes before. A heap gives
exactly that: its root comes before, or ties with, everything below it. `push` and `pop`
restore the heap by sifting one value up or down, as in the binary heap.

The function `_before` is the only place that knows whether the highest or the lowest
priority is first. Every other line is the same for a triage queue and for a scheduler.
Libraries do the same thing with a comparison function supplied by the caller.

`change_priority` has to find the item first, and the heap is no help: its order says
nothing about where a given item is. So the queue keeps the `position` map and updates it
in every swap. Watch the two writes to `position` that follow each swap in the tree. With
the map, finding an item is one read. After the change, only one direction can be wrong. If
the item is now served sooner, only its parent can object, so it sifts up; otherwise only
its children can, and it sifts down.

The merge is correct because each list is sorted: the smallest value not yet merged must be
the head of some list, and the heads are exactly what the queue holds.

## Cost

The same interface can be built in other ways. With `n` items waiting:

| | Unsorted array | Sorted array | Binary heap |
|---|---|---|---|
| push | O(1) | O(n) | O(log n) |
| peek | O(n) | O(1) | O(1) |
| pop | O(n) | O(1) | O(log n) |
| change_priority, place known | O(1) | O(n) | O(log n) |
| Build from n items | O(n) | O(n log n) | O(n) |

An unsorted array just appends, and then has to search everything for the item that is
first. A sorted array keeps that item at its end, and pays on every push by shifting items
to make room. Each is fast at one end and slow at the other. The heap is `O(log n)` at both,
which is what matters when pushes and pops are mixed, as they are in all three uses.

Merging `k` lists holding `n` values in all pushes and pops each value once, through a heap
of at most `k`: `O(n log k)`. Comparing all `k` heads every time would be `O(n k)`. On
screen the heap has three slots, so nothing ever moves more than one level.

The position map has a price. Every swap in the heap costs two more writes, which is why
the Operations panel counts several times more writes than swaps, and the map needs a slot
for every item that might ever wait.

## Pitfalls

- **Ties.** In **Equal priorities do not leave in arrival order**, four items all have
  priority 5 and leave in the order 0, 3, 2, 1. A heap is not stable. Where first come,
  first served matters among equals, make the priority a pair: the priority, then the
  arrival number.
- **Which end is first.** C++ `std::priority_queue` serves the largest first; Python, Java
  and C# serve the smallest. Negating the priority is the usual trick for the other order,
  and it fails for the most negative integer. A comparison function is safer.
- **Changing a priority behind the queue's back.** If an item's priority is altered where
  it sits, without sifting, the heap order is silently broken and later pops come out wrong.
- **Forgetting the map in a swap.** One missed update and `change_priority` moves the wrong
  slot.
- **A stale handle.** Changing an item that has already been served must be detected. Here
  `position` holds -1 for it and the call is refused.

## In practice

- Python: `heapq`, a set of functions over a list, smallest first. Push tuples such as
  `(priority, count, item)`. `queue.PriorityQueue` wraps it for use between threads.
- C++: `std::priority_queue<T, Container, Compare>`, largest first unless given
  `std::greater<>`.
- C#: `PriorityQueue<TElement, TPriority>`, smallest first, with element and priority kept
  apart as they are here.
- Java: `java.util.PriorityQueue<E>`, smallest first by natural order or by a `Comparator`.

None of the four can change a priority efficiently. The common workaround is **lazy
deletion**: push the item again with its new priority and, when an out-of-date entry reaches
the root, pop it and throw it away. Dijkstra's algorithm is usually written this way. The
queue grows with the number of pushes rather than the number of items, but needs no position
map. A heap with a map, like this one, is called an indexed priority queue.

Priority queues drive shortest-path and spanning-tree algorithms, Huffman coding, event
simulations, timers and schedulers in operating systems, and the merging of sorted runs in
external sorting and in databases.
