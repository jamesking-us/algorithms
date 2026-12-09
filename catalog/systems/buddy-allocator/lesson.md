## The idea

A memory allocator hands out pieces of a heap and takes them back in any order. The hard part
is freeing: two free pieces next to each other should become one larger piece again, and
finding the neighbours of a freed piece is slow in a general free-list allocator. The
**buddy system** makes it fast by restricting the shapes. The heap is 2^k units, and every
block is 2^j units at an address that is a multiple of 2^j. A request is rounded up to a power
of two. If no free block of that size exists, a larger one is split in halves, and halves of
halves, until one is the right size. The two halves of a split are **buddies**. When a block
is freed and its buddy is free and whole, the two merge back into their parent, which may
merge with its own buddy, and so on up.

The `memory` row shows the heap, one bar per unit. The first unit of each block, free or in
use, holds the block's size, so the tall bars mark where blocks start and how large they are;
the name below a run of units is the request that holds it. The `blocks` tree shows how the
heap has been split: a node is a block, its value is the block's size and the note beside it
its address. A blue node has been **split**; a green leaf is **allocated**; a plain leaf is
free. The `free lists` hold the free blocks by size: list k holds the addresses of the free
blocks of 2^k units, and a request searches upwards from the list of its own size.
`wasted inside blocks` counts the units handed out but not asked for.

## Why it works

The buddy of the block of 2^j units at address a is at a XOR 2^j: flipping bit j moves
between the lower and upper half of the parent block. So freeing never searches the heap. It
computes one address and looks for it in one free list, then repeats one level up. Because
every block is aligned to its own size, two blocks can only merge if they are buddies, and
merging buddies always yields an aligned block of the next size.

- **split-and-merge**: a heap of 32. A (3 units) splits the heap down to a block of 4, and
  B, C and D fill in beside it. After A and C are freed, 16 units are free, yet E's request
  for 12, rounded up to 16, fails: the free space is two blocks of 8 at 0 and 24, and they
  are not buddies. Freeing B and then D lets the merges run all the way up, the tree
  collapses back to the root, and F gets a block of 16.
- **rounding-up**: a heap of 64 and requests for 9, 17, 5, 3, 3 units. Each is rounded up, to
  16, 32, 8, 4 and 4: those fill the heap exactly, though only 37 units were asked for. 27
  units are wasted inside the blocks, and F's request for a single unit fails.
- **not-buddies**: a heap of 16 split into four blocks of 4 for A to D. Freeing B (at 4) and C
  (at 8) leaves 8 adjacent free units, but B's buddy is A at 0 and C's buddy is D at 12, so
  nothing merges and E's request for 8 fails. Once A is freed, A and B merge into a block of 8
  at 0, and F's request for 8 succeeds.

## Cost

With a heap of 2^k units, an allocation searches at most k + 1 free lists and splits at most
k times; a free merges at most k times. Each step is O(1) when the free lists are doubly
linked lists or bitmaps; here, finding the buddy scans one free list, which adds a factor of
its length f. So both operations are O(log n) for a heap of n units, plus the list scans. The
bookkeeping is a size per block and the free lists, O(n) in the worst case.

## Pitfalls

- **Internal fragmentation.** Rounding up wastes up to half of every block: a request for
  17 units in **rounding-up** gets 32. Allocators that use buddy blocks for large requests
  serve small objects from slabs carved out of them.
- **External fragmentation remains.** Free memory can be plentiful but in pieces that cannot
  merge, as **split-and-merge** and **not-buddies** both show.
- **Adjacent is not buddy.** Merging two free neighbours that are not buddies would create a
  block of the wrong alignment, which breaks the XOR rule for every later free.
- **Check the buddy is whole.** A buddy that has been split further is not free as a block,
  even if some of its parts are. Here only whole free blocks are in the free lists, so this
  is automatic.
- **Remember the size.** Freeing needs the block's order; it is stored in the block's
  header here, or in a separate table indexed by address.

## In practice

The Linux kernel manages physical memory with a buddy allocator over pages, with blocks of
up to 2^10 pages; `/proc/buddyinfo` shows how many free blocks of each order each memory zone
has. The slab and SLUB allocators sit on top of it for small objects. Buddy allocation is
also common in GPU memory managers, embedded and real-time systems, and some file systems'
allocators for disk blocks.
