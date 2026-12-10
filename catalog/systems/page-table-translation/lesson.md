## The idea

Every program sees its own **virtual address space**, as if it had the machine's memory to
itself. The hardware's memory management unit (MMU) translates each virtual address into a
**physical address** on every single access. Memory is managed in fixed-size **pages**: the high
bits of an address name the page, and the low bits, the **offset**, say where in the page the
byte is. Translation replaces the virtual page number by the number of the physical **frame**
that holds the page, and keeps the offset.

A single table with an entry for every virtual page would be huge and mostly empty, so the page
number is split again. In this topic's tiny machine a virtual address has 10 bits: 2 bits of
**directory** index, 3 bits of **table** index and 5 bits of offset, coloured as ranges in the
`virtual address` text. Translation walks two levels:

1. the `directory` entry for the directory index gives the frame that holds a **page table**;
2. that page table's entry for the table index, a cell of the `page tables` table, gives the
   frame holding the page.

The `frames` table shows what each physical frame holds: the directory in frame 0, page tables
`T0`, `T1`, … and pages `p2`, `p3`, …. An empty entry at either level is a **page fault**: the
operating system takes a free frame, fills the entry, and the access goes ahead. If no frame is
free the access fails.

Walking two tables costs two extra memory reads per access, so the MMU keeps a **TLB**
(translation lookaside buffer), a tiny cache of recent translations. Each access first checks the
`TLB` table; a hit gives the frame at once and updates its `last use`. On a miss the walk happens
and its result replaces the least recently used TLB entry. The `physical address` text shows the
result: the frame number followed by the unchanged offset. The variables count `TLB hits`, `TLB
misses` and `page faults`.

## Why it works

The split works because address bits compose: the page number times the page size plus the
offset is the address, and the same holds in physical memory, so swapping the page number for a
frame number moves the whole page at once and leaves every byte at the same offset within it.
Two levels save space because a directory entry that is empty stands for a whole page table that
need not exist: a program that touches only a few regions of a large address space pays only for
the page tables of those regions. The TLB works because programs show **locality**: the next
access is very likely on a page used a moment ago.

- **locality**: fourteen accesses that stay on pages 2, 3 and 4, all in the region of directory
  entry 0. The first access faults twice, once for page table T0 and once for page 2; pages 3 and
  4 fault once each. After that the TLB answers every access: 11 hits and 3 misses.
- **sparse**: ten addresses spread over the whole 1 KB space. Each new region needs its own page
  table, so all four directory entries fill up and the ten page faults use ten frames, four of
  them for page tables and only six for the pages themselves. Only 3 of 10 accesses hit the
  TLB.
- **tlb-thrash**: pages 0 to 4 are visited in turn, again and again, through a TLB of four
  entries. Each page is loaded only once, but the least recently used entry is always the one
  needed next, so all 12 accesses miss the TLB. Locality has to fit in the TLB to help.

## Cost

A TLB hit adds essentially nothing to an access. A miss costs one memory read per level: two
here, four or five on modern 64-bit processors, which is why the TLB matters so much. A page
fault costs far more, as the operating system must find a frame and, for a page stored on disk,
read it in: microseconds to milliseconds instead of nanoseconds. The space for page tables grows
with the number of regions in use, not with the size of the address space; a single-level table
for a 48-bit address space with 4 KB pages would need 2³⁶ entries per process.

## Pitfalls

- **Count the page tables too.** Page tables live in frames themselves; a sparse address space
  can spend a surprising share of memory on them, as **sparse** shows.
- **A big working set defeats the TLB.** Cycling through one page more than the TLB holds misses
  every time under LRU (**tlb-thrash**). Huge pages (2 MB or 1 GB) let one TLB entry cover far
  more memory.
- **The TLB must be kept consistent.** When the operating system changes a page table entry, the
  cached translation must be invalidated, on every processor that may hold it (a "TLB
  shootdown"). Switching processes either flushes the TLB or tags entries with an address-space
  id.
- **Offsets never change.** Only the page number is translated; adding the offset to the frame
  number, instead of placing it after the frame bits, is a common mistake when working by hand.

## In practice

Every general-purpose processor works this way. x86-64 uses four levels (five on recent chips)
of 512-entry tables over 4 KB pages, with a two-level TLB of a few thousand entries; ARM64 and
RISC-V are similar. The hardware walks the tables by itself on a TLB miss, and the operating
system handles the page faults: loading pages lazily when first touched, copying them on write
after `fork`, and swapping them to disk under memory pressure. Virtual machines add a second
layer of translation (guest to host physical), which is why TLB misses are especially costly
inside them.
