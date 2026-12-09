## The idea

A cache keeps c pages and must choose a victim when a new page comes in. **LRU** evicts the
page used longest ago. It adapts well to recency, but a single long **scan** (a sequential
read of data used once, such as a backup or a table scan) flushes the whole cache, pushing out
pages that are used again and again. Policies that count frequency resist scans but are slow
to forget pages that were popular long ago. The **adaptive replacement cache** (ARC, Megiddo
and Modha, 2003) balances the two and tunes the balance by itself as the workload changes.

ARC keeps four lists, each least recently used first, drawn from their name node on the
left:

- **T1** holds cached pages that have been seen only once lately (recency);
- **T2** holds cached pages that have been seen at least twice (frequency);
- **B1** and **B2** are **ghost** lists: they hold only the page numbers, not the data, of
  pages recently evicted from T1 and T2.

T1 and T2 together hold at most c pages, and so do T1 and B1. A target **p** says how many of
the c cache slots T1 should get. A hit moves the page to the recent end of T2. A miss that
finds the page in a ghost list (a **ghost hit**) means that side was evicted too soon: a ghost
hit in B1 raises p, so T1 gets more room; a ghost hit in B2 lowers it. When room is needed,
ARC evicts the oldest page of T1 if T1 is larger than p, and otherwise the oldest page of T2,
remembering it in the matching ghost list.

The `hits` table runs the same references through ARC and, below it, through a plain LRU
cache of the same size, one column per reference: a **Hit**, a **Miss** or, for ARC, a
**Ghost hit**. The counters `ARC hits` and `LRU hits` keep score. The `target` chart plots p
and the actual size of T1 after every reference.

## Why it works

A page reaches T2 only by being used twice while ARC still remembered it, so T2 holds the
pages with evidence of reuse. A scan's pages are each used once and stay in T1, where they
evict one another rather than T2's pages, whenever T1 is above its target. The ghost lists
measure what each choice cost: a ghost hit in B1 says a slightly larger T1 would have turned
that miss into a hit, and p moves by an amount proportional to how much more likely that was,
the ratio of the ghost list sizes. So p follows whichever side is currently paying off.

- **scan**: pages 1, 2 and 3 are used repeatedly, then pages 5 to 9 are read once each,
  then 1, 2, 3 come back. In LRU the five scan pages push out the whole cache of 4, so 1, 2 and 3
  miss again. In ARC, 1, 2 and 3 are in T2, and the scan pages only replace one another in
  T1. ARC 10 hits, LRU 7.
- **adapting**: two working sets, 1–3 and then 4–6, each used twice; then 1–3 again, a scan
  of 7–9, and 1–3 once more. When 4 and 5 return, they are found in the ghost list B1, and p
  rises to 2 to give T1 more room. When 1, 2 and 3 return they are ghost hits in B2, and p
  falls back to 0. That protects them through the scan: at the end ARC hits on 1, 2 and 3,
  while LRU has lost them. ARC 7 hits, LRU 6.
- **new-working-set**: pages 1–4 are used twice, then the workload moves to 5, 6, 7.
  ARC protects the old pages in T2 at first, keeps evicting 5, 6 and 7 from the small T1, and
  needs two ghost hits in B1 to raise p from 0 to 3 before the new set fits. LRU simply
  forgets the old pages, and wins 10 to 8. Adapting costs a few misses each time the workload
  changes.

## Cost

Each list is a linked list with a hash table mapping each page to its node, so a hit, a miss
and every move between lists take O(1). This code finds pages by scanning the lists, untraced,
to keep the picture simple. ARC keeps up to 2c page numbers in all, c of them ghosts: O(c)
space, where the ghosts cost a few bytes each and no page data.

## Pitfalls

- **Ghosts are not cached.** A ghost hit is still a miss: the page must be read again. The
  ghost lists only tell ARC which way to move p.
- **Keep the lists bounded.** T1 + B1 must stay within c, and all four lists within 2c;
  otherwise the ghost lists grow without limit and the ratios that drive p become
  meaningless.
- **Integer arithmetic for p.** For a ghost hit in B1 the paper moves p up by 1, or by
  |B2| / |B1| if B2 is the larger ghost list (and symmetrically for B2). This code rounds the
  ratio down, so p stays a whole number of pages in every implementation.
- **Not always better than LRU.** On a workload that simply moves to a new working set, as in
  **new-working-set**, ARC pays for its memory of the past.
- **Patents.** IBM held a patent on ARC, which kept some open-source projects from using it
  (PostgreSQL adopted it briefly in 2004 and replaced it). The patent, filed in 2002, has
  since expired.

## In practice

ZFS caches file data in memory with its ARC, an extended version of this algorithm, and its
second-level cache on SSD is called the L2ARC. IBM's DS8000 storage controllers use ARC. The
same ideas, protecting pages that are reused and keeping ghost entries to judge evictions,
appear in later policies such as CAR (ARC with clock lists), LIRS, 2Q, and the TinyLFU
admission filter used by the Caffeine library for Java.
