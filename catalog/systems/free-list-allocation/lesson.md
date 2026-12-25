## The idea

`malloc` and `free` manage a **heap**: one region of memory handed out in blocks of any size
and returned in any order. The allocator here keeps a **free list**, a linked list of the
free blocks in address order. Each node holds the block's size, and the note beside it
(`@10`) gives its address.

The `memory` array is the heap, one bar per unit. The first unit of every block is its
**header** and holds the block's size; the other units hold 0. Allocated blocks are named
ranges under the bars (`A`, `B`, ...), and the free space between them is dimmed.

- **Allocate** `n` units: walk the free list (the `cur` tag) and choose a block of at least
  `n` units. **First fit** takes the first one found. **Best fit** takes the smallest,
  and **worst fit** the largest, so both must walk the whole list; `choice` marks the best
  candidate so far. Hand out the front of the block and leave the rest, if any, in the list
  with a new header. An exact fit removes the node.
- **Free** a block: walk to its place in address order and insert a node for it. Then
  **coalesce**: if the next free block starts where this one ends, absorb it; if the
  previous free block ends where this one starts, let it absorb this one. A header that is
  swallowed becomes 0.

`total free` and `largest free block` are the two numbers that describe fragmentation.

## Why it works

The free list always holds exactly the free blocks, in address order, and because every
free is followed by coalescing, **no two free blocks are ever adjacent**. Each free block is
as large as it can be, which is the best the allocator can do without moving allocated
blocks. Address order is what makes coalescing cheap: a freed block's possible neighbours
are the nodes just before and just after its place in the list.

The first three inputs run the same requests with the three policies. After `A`, `C` and `E`
are freed, the holes are 7, 4, 10 and 2 units.

- **First fit** puts `G` (4) in the first hole, at 0, and `H` (6) in the 10-unit hole.
  Then `I` asks for 9 units: 13 units are free, but the largest block is 4, and the request
  fails. This is **external fragmentation**. Freeing `B` lets its block merge with the free
  blocks on both sides into one block of 10 at address 4, and `J` (9) fits.
- **Best fit** puts `G` into the 4-unit hole exactly and `H` into the 7-unit hole, so the
  10-unit hole survives for `I`. But best fit leaves one-unit splinters behind (`@6` and
  `@26`) that no request can use, and at the end only 7 units are free.
- **Worst fit** carves `G` out of the 10-unit hole so that the remainder (6) stays useful,
  but in doing so it destroys the only hole big enough for `I`. Both `I` and `J` fail.

No policy wins on every sequence. **Every other block freed** shows the plainest case of
fragmentation: half the heap, 12 units, is free, but in four blocks of 3, so a request for 6
fails until freeing `B` merges three blocks into one of 9.

## Cost

Allocation walks the free list: O(f) for f free blocks, where first fit often stops early
and best and worst fit never do. Freeing walks to the insertion point, also O(f), and
coalescing is O(1) once there. The list costs no extra memory, because each free block can
hold its own size and link. Real allocators store a size at the end of each block as well
(a boundary tag), so that freeing can find the neighbours in O(1) without walking the list.

## Pitfalls

- **Forgetting to coalesce.** Without it, a heap that is mostly free fills with small
  blocks, and large requests fail for ever.
- **Coalescing only one side.** Freeing `B` in **First fit** must merge with both
  neighbours; merging with one leaves two adjacent free blocks.
- **Best fit is not best for fragmentation.** It tends to leave tiny unusable remainders.
  First fit is usually as good and faster.
- **Splitting off slivers.** Real allocators round sizes up and refuse to split off a
  remainder too small to hold a header and a link; they hand out the whole block instead
  (internal fragmentation).
- **Freeing twice, or a block that was never allocated,** corrupts the free list. This
  version ignores a name it does not know; C's `free` does not check.

## In practice

General-purpose allocators such as glibc's `malloc` (ptmalloc), jemalloc and tcmalloc keep
many free lists, segregated by size class, so that a request goes straight to a list of
blocks of about the right size; within a size class they use first fit or best fit, and they
merge free neighbours. glibc does that with boundary tags; the other two keep their records of
pages outside the blocks. Kernels use buddy allocators for pages and slab allocators for
objects of a fixed size. The garbage collectors of the JVM and .NET avoid fragmentation by
moving live objects together (compaction), which a C allocator cannot do because programs
hold raw addresses.
