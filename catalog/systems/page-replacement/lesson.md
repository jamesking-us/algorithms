## The idea

Virtual memory keeps only some of a program's pages in physical memory, in a fixed number of
**frames**. When the program touches a page that is not in a frame, a **page fault** occurs:
the operating system loads the page from disk, and if every frame is full it must first
**evict** a page. A fault costs a disk access, thousands of times slower than a memory
access, so the choice of victim matters. Three policies are run on the same **reference
string**, the sequence of pages the program touches:

- **FIFO** evicts the page that was loaded longest ago. The `FIFO queue` in the tray holds
  the pages in loading order; the victim is at its front.
- **LRU** (least recently used) evicts the page whose last use is longest ago.
- **Optimal** (Belady's algorithm) evicts the page that will not be needed for the longest
  time, or one that is never needed again. It looks into the future, so it cannot be built,
  but it is the yardstick for the others.

Each policy has its own table. A column is one reference, headed by the page referenced,
and shows the frames after it. A yellow cell is a fault: the page was just loaded into that
frame. A pink cell is a hit: the page was already there. The fault counters (`FIFO faults`
and so on) rise with each yellow cell, and the captions say why LRU and optimal chose each
victim.

## Why it works

All three exploit or measure **locality**: programs tend to reuse the pages they used
recently. LRU bets on it directly, treating the recent past as a forecast of the near future.
FIFO only knows when a page arrived, not whether it is still in use, so it happily evicts a
page that is read all the time. Optimal is provably best: any other choice of victim can be
changed, one eviction at a time, into optimal's choice without adding a fault.

On **the textbook reference string in three frames** the counts are FIFO 15, LRU 12 and
optimal 9. Look at columns 4 to 6 (counting from 0): page 0 is a hit at reference 4, FIFO
evicts it at reference 5 because it was loaded early, and faults on it again at reference 6.
LRU evicts page 1 there instead, and keeps 0.

LRU and optimal are **stack algorithms**: the pages held in k frames are always among those
held in k + 1 frames, so more memory never causes more faults. FIFO is not. **Belady's
string in three frames** takes 9 faults under FIFO; **the same string in four frames** takes
10. With four frames, loading page 5 at reference 6 evicts page 1 just before it is needed,
and from then on each fault evicts the very page needed next. LRU drops from 10 faults to 8
and optimal from 7 to 6, as a stack algorithm must.

**A loop over four pages in three frames** is LRU's worst case: the page needed next is
always the one used longest ago, so LRU and FIFO evict it and fault on every reference.
Optimal faults 6 times, half as often.

## Cost

With k frames and n references, finding a page and choosing a FIFO victim take O(k) per
reference here (O(1) with a hash table and the queue). LRU scans k last-use times, O(k), or
O(1) with a hash table and a linked list in recency order. Optimal scans ahead for each
frame's next use, O(k · n) per fault, O(n²) in the worst case overall; with precomputed
next-use positions it drops to O(log k) per reference. Space is O(k) beyond the reference
string.

## Pitfalls

- **Optimal is not an option.** It needs the future. It is used offline, to judge how far
  from ideal a real policy is on a recorded trace.
- **Exact LRU is too expensive in hardware.** It needs a timestamp or a list update on
  every memory access, not just on faults. Real systems approximate it with a reference bit
  per page: see the clock algorithm.
- **More memory can hurt FIFO.** Belady's anomaly is rare in practice, but it means FIFO's
  behaviour cannot be predicted from smaller experiments.
- **Thrashing.** When the pages a program is actively using (its working set) do not fit,
  every policy faults constantly, as in the loop. The cure is more memory or fewer running
  programs, not a better policy.
- **Ties.** Optimal may find several pages that are never used again. Any of them is a
  correct choice; this code takes the lowest frame.

## In practice

Operating systems use approximations of LRU: the clock algorithm and its variants in BSD,
Linux's active and inactive lists (and, more recently, its multi-generational LRU), and
working-set based policies in Windows. The same problem appears in every cache: CPU caches
use LRU or pseudo-LRU within a set, databases use LRU variants for their buffer pools, and
web caches use LRU, LFU or adaptive mixes of the two such as ARC.
