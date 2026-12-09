## The idea

An ordinary array has a fixed length, chosen when its memory is allocated. A dynamic array
(`list` in Python, `std::vector` in C++, `List<T>` in C#, `ArrayList` in Java) lets you
keep appending. It does this with an ordinary array and two numbers:

- **capacity**: how many slots the block of memory has;
- **size**: how many of them hold values. The rest are spare, waiting for appends.

An append writes into the first spare slot and adds one to the size. That is one write.
When there is no spare slot, the block cannot simply be made longer, because the memory
after it may belong to something else. So the array **moves**: it allocates a new, larger
block, copies every value across, and frees the old one. Then it appends as usual.

On screen there are two regions of memory, block A and block B. Raised bars are values,
flat tiles are spare slots, and a region with no tiles is not allocated. In **Doubling**
the values hop from one region to the other each time the block fills, and each hop is
twice as long as the one before. The **copies** variable counts every value copied by a
move.

## Why doubling

How much larger should the new block be? The two growth inputs append the same twelve
values and differ only in that.

| Rule | Moves | Copies | Copies for n appends |
|---|---|---|---|
| **Doubling** (start at 1 slot) | 4 | 1 + 2 + 4 + 8 = 15 | fewer than 2n |
| **Adding 2 slots** (start at 2) | 5 | 2 + 4 + 6 + 8 + 10 = 30 | about n² / 4 |

With a fixed increase, moves come at a steady rate and each one is longer than the last,
so the total grows with the square of n. A million appends, adding two slots at a time,
copy about 250 billion values.

With doubling, each move is twice as long as the last but twice as far away. The copies
add up to 1 + 2 + 4 + … which is always less than twice the final size. A million appends
copy fewer than two million values.

So although one append can cost O(n), n appends cost O(n) altogether, which is O(1) each
on average. This is an **amortised** bound: a guarantee about the total of a sequence of
operations, with no assumption about luck or about the input.

One way to see it is to charge every append three units of work instead of one. One unit
pays for its own write. The other two are saved. When a block of capacity c fills, the
c / 2 values appended since the last move have saved c units between them, which is
exactly what copying all c values costs.

Any constant factor larger than 1 gives the same result. Real libraries use between 1.125
and 2: a smaller factor wastes less memory, a larger one moves less often.

## Shrinking

After many removals most of the block may be spare. Some implementations give memory back
by moving to a smaller block. When should they do it?

**Shrinking when half full** is the obvious rule, and it is wrong. In that input the array
has four values in a block of four. One append doubles the block to eight; one pop leaves
it half full, so it halves to four; the next append doubles it again. Every operation at
that boundary moves the whole array: 32 copies for 12 operations, and O(n) per operation
for as long as the pattern continues.

**Shrinking when a quarter full** fixes it. After any move, up or down, the block is about
half full, so a long run of operations must happen before the next move in either
direction. The amortised cost stays O(1).

## Cost

| Operation | Cost |
|---|---|
| Read or write position i | O(1) |
| Append | O(1) amortised, O(n) when the block is full |
| Remove the last value | O(1) (amortised, if the array shrinks) |
| Insert or remove at position i | O(n − i), to shift the values after it |
| Memory | O(n): at most a constant factor more slots than values |

Reading position 0 and position 7 at the end of **Doubling** costs the same single read.
That is what the contiguous block buys, and it is why the array pays for moves rather than
linking separate pieces together.

## Pitfalls

- **Growing by a fixed number of slots.** It looks thrifty and makes building the array
  quadratic.
- **Shrinking at the same threshold as growing.** Use a gap, such as growing when full and
  shrinking when a quarter full.
- **Holding on to positions in the block across an append.** A move puts every value at a
  new address. In C++ an iterator, pointer or reference into a `std::vector` is invalid
  after any append that reallocates. Java and C# have no raw pointers into the block, but
  both throw if a list is changed while a loop is iterating over it.
- **Confusing size and capacity.** Slots past the size hold nothing meaningful. Reading
  them is a bug even though the memory is there.
- **Appending in a loop when the final size is known.** Reserve the capacity first
  (`reserve`, `EnsureCapacity`, `ensureCapacity`) and no move happens at all.
- **Assuming every append is fast.** The average is constant but one append in a while
  takes time proportional to the size. Where a pause matters, such as audio or control
  loops, reserve in advance.

## In practice

This is the default sequence container in almost every language, and usually the right
choice: values sit side by side in memory, which suits processor caches far better than a
linked list does, even for workloads where the linked list looks better on paper. Stacks,
binary heaps, hash tables and string builders are built on it, and hash tables grow in the
same way for the same reason. The details vary: CPython grows a list by about an eighth,
Java's `ArrayList` by a half, and most C++ libraries by a factor of 1.5 or 2. Java and
C++ never shrink a block without being asked; CPython does, once a list falls below half
of its block, and leaves some spare room when it does so that the next appends are cheap.
