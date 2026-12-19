## The idea

A deque (say "deck": a double-ended queue) lets values in and out at both ends. It has four
operations: `push_front`, `push_back`, `pop_front`, `pop_back`. Use only the back and it is a
stack; push at the back and pop at the front and it is a queue.

This one lives in a circular array, like the circular buffer, but now both ends move in both
directions. On screen each bar is a slot. The highlighted bars hold the deque's values; a
plain bar is a free slot showing a leftover number. `front` is under the first value. `back`
is under the slot just past the last value, where the next `push_back` will write. `count`
is how many values are held.

## Why it works

The values are the `count` slots starting at `front` and going forward, wrapping from the
last slot to slot 0 if they must. `back` is the slot after them.

- **push_back:** write at `back`, then step `back` forward.
- **pop_back:** step `back` backward, then read there.
- **push_front:** step `front` backward, then write there.
- **pop_front:** read at `front`, then step `front` forward.

The two ends are mirror images with one difference: `front` rests on a value and `back`
rests on a free slot, so the front moves before a push and the back moves after one.

Stepping backward from slot 0 gives the last slot. In **push_front steps backwards past slot
0**, the deque starts at slot 0, so the first `push_front` has nowhere to go but the far end
of the array. After two of them the array reads 4, 9, 0, 0, 2, 7 while the deque, from front
to back, is 2, 7, 4, 9: its order starts at `front`, not at index 0. **The back wraps too, in
both directions** does the same at the other end.

As in the circular buffer, `front` and `back` on the same slot means either full or empty,
and `count` says which. **Full: front and back meet, and both pushes are refused** and **In
at the front, out at the back, then empty** show the two cases. In the second, one value
goes in at the front and comes out at the back: with a single value, both ends are the same
slot.

## Cost

| Operation | Time |
|---|---|
| Push or pop at the front | O(1) |
| Push or pop at the back | O(1) |
| Read the k-th value from the front | O(1): it is in slot `(front + k) % capacity` |

Space is the fixed capacity.

## Pitfalls

- **Stepping backward with `%`.** In C, C++, C#, Go, Java, Rust and TypeScript, `(0 - 1) % capacity` is -1, not the
  last slot. Add the capacity first: `(i - 1 + capacity) % capacity`. Python's `%` already
  gives the last slot.
- **Which slot an end rests on.** Here `front` is on a value and `back` is on a free slot.
  Moving and reading in the wrong order at either end returns a leftover.
- **Full or empty?** The same ambiguity as in the circular buffer, with the same answers:
  keep a count or sacrifice a slot.

## In practice

A deque serves where work arrives at one end but sometimes has to be taken from, or put
back at, the other: sliding-window algorithms, undo histories with a size limit, and
work-stealing schedulers, where a thread takes its own tasks from one end and idle threads
steal from the other.

Java's `ArrayDeque` is a circular array that grows when full. C++'s `std::deque` and Python's
`collections.deque` are built from blocks rather than one ring, and offer the same four
operations in O(1). In C#, `LinkedList<T>` provides them as `AddFirst`, `AddLast`,
`RemoveFirst` and `RemoveLast`.
