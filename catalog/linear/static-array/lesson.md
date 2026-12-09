## The idea

An array is a row of equal-sized slots, side by side in one block of memory, numbered from
0. A static array has a fixed number of slots, its **capacity**, decided when it is created.
It may hold fewer values than that: the first `size` slots are in use and the rest are spare.

On screen each bar is a slot, with its index underneath and its number on top. The line
marked `in use` runs under slots 0 to `size - 1`. The dimmed bars beyond it are spare slots;
they still show a number, because memory always holds something, but that number is not
part of the array.

## Why it works

Because the slots are the same size and sit in a row, the position of slot `i` is a matter
of arithmetic: the start of the block plus `i` slot widths. Reading a value is one step,
whichever slot it is. In **Read by index: one step, wherever the value is**, the first, the
last and a middle value each take a single read. The fourth read asks for index 6: the slot
exists, but `size` is 6, so no value is there and the read is refused.

The same layout makes changes in the middle expensive, because the values must stay packed
with no gaps.

- **Insert at an index:** every value from that index on moves one slot to the right, last
  one first so that nothing is overwritten. Then the new value goes into the freed slot.
- **Remove at an index:** every value after it moves one slot to the left, closing the gap.

Each move is a read and a write. In **Insert: the nearer the front, the more values shift
right**, inserting at the end moves nothing, inserting in the middle moves three values, and
inserting at index 0 moves all seven. **Remove: every value after the gap shifts left**
mirrors it. After a removal the old last slot still shows its value, dimmed: `size` went
down, nothing was erased.

The capacity never changes. In **A full array refuses to grow**, an insert into a full
array is refused until a removal makes room.

## Cost

| Operation | Time |
|---|---|
| Read or overwrite the value at an index | O(1) |
| Insert or remove at the end | O(1) |
| Insert or remove at index `i` | O(n - i): one move for each value after it |
| Insert or remove at the front | O(n) |

Space is the capacity, whether it is used or not.

## Pitfalls

- **Capacity is not size.** An index can be inside the block and still out of range. Check
  against `size`.
- **Shifting in the wrong direction.** When making room, start from the right. Starting from
  the left copies one value over all the others.
- **Off by one.** Insert accepts indices 0 to `size`: inserting at `size` appends. Get and
  remove accept 0 to `size - 1`.
- **No bounds check.** In C++ an index outside a plain array or `std::array` is undefined
  behaviour with `[]`. Java and C# throw an exception instead. So does Python, except that
  it reads a negative index as counting from the end.

## In practice

Arrays are the default container. Reading is as fast as memory allows, and neighbouring
values share cache lines, so a pass over an array is hard to beat. Most other structures in
this guide are built on one.

Fixed-size arrays are `int[]` in Java and C#, and built-in arrays or `std::array` in C++.
Their length is fixed at creation; the split into capacity and size shown here is what the
growable types add on top: `std::vector`, Java's `ArrayList`, C#'s `List<T>`. Python's `list`
is one of those growable arrays too, so `list.insert(0, x)` shifts every value just as this
lesson shows.
