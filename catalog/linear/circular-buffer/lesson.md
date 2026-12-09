## The idea

A queue in a plain array has a problem: taking the first value out leaves a hole at slot 0,
and closing the hole means shifting everything else. A circular buffer (or ring buffer) never
shifts. It lets the queue drift along the array and, on reaching the last slot, continue at
slot 0 as if the array were bent into a ring.

On screen each bar is a slot. The highlighted bars hold the values that are in the buffer;
a plain bar is a free slot, and the number on it is a leftover. `head` is under the oldest
value, the next to leave. `tail` is under the slot the next value will go into. `count` is
how many values are held.

## Why it works

Both labels only ever move forward, one slot at a time, and the step after the last slot is
slot 0: `(i + 1) % capacity`.

- **Enqueue:** write the value at `tail`, step `tail` forward.
- **Dequeue:** read the value at `head`, step `head` forward.

The held values are always the `count` slots starting at `head` and going forward, wrapping
if they must; `tail` is the slot just after them. In **Tail, then head, wrap around to slot
0** the fifth value fills the last slot, `tail` jumps to slot 0, and the next value lands
there, to the left of the older ones. Later `head` follows it round.

**A long stream through four slots** shows what this buys: six values pass through an array
of four, and no value is ever moved.

`head` and `tail` on the same slot can mean two things. In **Full: tail catches up with
head, and enqueue is refused**, they meet because every slot is taken. In **Empty: head
catches up with tail, and dequeue is refused**, they meet because none is. That is why the
buffer keeps `count`. After the refused dequeue, notice where the next value goes: into the
slot where the labels met, not back at slot 0.

## Cost

| Operation | Time |
|---|---|
| Enqueue | O(1) |
| Dequeue | O(1) |

Space is the fixed capacity. Nothing is allocated or shifted while the buffer runs.

## Pitfalls

- **Forgetting to wrap.** Stepping with `i + 1` alone runs off the end of the array.
- **Full or empty?** `head == tail` cannot tell them apart. Keep a count, as here, or leave
  one slot always unused so that the two labels meet only when the buffer is empty.
- **Reading in array order.** After a wrap, slot 0 holds a newer value than the last slot.
  The order of the values starts at `head`, not at index 0.
- **What a full buffer should do.** This one refuses. Many real ones overwrite the oldest
  value instead, which suits a log of the most recent events. Decide which you want.

## In practice

Circular buffers sit wherever data arrives and leaves at different rates and memory must not
grow: audio and network buffers, keyboard input, a history of the last few readings from a
sensor.

C#'s `Queue<T>` and Java's `ArrayDeque` are circular arrays that grow when they fill, and
Java's `ArrayBlockingQueue` is one of fixed capacity. In Python, `collections.deque(maxlen=n)`
gives a bounded buffer that drops the oldest value when a new one arrives at a full buffer.
The C++ standard library has no circular buffer; `std::queue` over `std::deque` is the usual
substitute.
