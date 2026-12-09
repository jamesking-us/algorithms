## The idea

LRU evicts the page used longest ago, but keeping pages in exact order of use means doing
work on every memory access, which hardware cannot afford. The **clock** algorithm (also
called **second chance**) approximates LRU with one bit per frame.

The frames are arranged in a circle, drawn here as the `frames` array, whose last slot is
followed by the first. Below it, `reference bits` holds one bit per frame. On a real machine
the hardware sets a page's bit whenever the page is used; here a hit sets it, and so does
loading a page. A **hand** points at one frame.

When a page fault needs a victim, the hand sweeps forward:

- if the frame's bit is 1, the page has been used since the hand last passed: clear the bit
  (its second chance) and move on;
- if the bit is 0, the page has not been used for a whole turn of the hand: evict it, load
  the new page there with its bit set, and leave the hand just past it.

The reference string is the row of digits at the top, with `now` under the current
reference: yellow for a fault, pink for a hit. `faults` counts the clock's faults and
`LRU faults` gives, for comparison, what exact LRU takes on the same string.

## Why it works

A bit that is still 1 when the hand arrives means the page was used during the last turn of
the hand, so it is recent; a bit that is 0 means it was not. The hand thus divides pages
into recently used and not recently used, which is a coarse version of LRU's full order.
Among the pages that were not used, it evicts the one the hand reaches first, which is
roughly the one that has gone longest since the hand cleared its bit.

A hit costs only setting a bit; nothing is reordered. All the work happens at a fault, and
the sweep is short whenever many bits are 0.

In **One hot page among passing ones**, page 1 is used at every other reference. The first
fault with the frames full, at reference 3, finds every bit set: the hand clears them all,
comes round to page 1 and evicts it, just as LRU evicts page 1 there. Page 1 is loaded again
at once, and from then on its bit is set again each time it is used, so the hand clears it
and passes on, evicting the pages that are used only once. The clock takes 9 faults, the
same as LRU.

On **the textbook reference string** the clock takes 14 faults against LRU's 12. One bit
cannot tell a page used a moment ago from one used just after the hand passed, so the clock
sometimes evicts a page that LRU would keep. It still beats FIFO, which takes 15.

**A loop over four pages in three frames** shows the worst case. No page is ever hit, but
each was loaded with its bit set, so when a fault comes every bit is 1: the hand sweeps the whole circle
clearing them, comes back to where it started, and evicts that page. With all bits set the
clock degenerates to FIFO, here faulting on every reference, exactly as LRU does.

## Cost

A hit is O(1): set a bit. A fault is O(k) in the worst case for k frames, when the hand
must go round the whole circle. Every bit the hand clears was set by a hit or a load, so
over a whole run the hand clears at most one bit per reference: O(1) per reference on
average. Space is one bit per frame and
one hand.

## Pitfalls

- **Loading a page with its bit clear or set.** Here a new page gets its bit set, so it
  survives one sweep. Some versions clear it, which evicts pages that are never used again
  sooner but also evicts new pages before they have been used.
- **Forgetting the wrap-around.** The hand moves to frame 0 after the last frame. The
  arithmetic is `hand = (hand + 1) % frames`.
- **Expecting LRU's results.** The clock is an approximation. Its fault count is usually
  between FIFO's and LRU's, and can equal either.
- **Dirty pages.** A page that has been written must be saved to disk before it is evicted.
  Real systems keep a dirty bit as well and prefer clean victims, which this simple version
  ignores.

## In practice

The clock is the classic page replacement algorithm of Unix systems; BSD used a two-handed
version in which one hand clears bits and a second hand, a fixed distance behind, evicts
pages whose bits are still clear. Variants such as CLOCK-Pro and the clock version of ARC
(CAR) add history to resist scans. Linux's page reclaim scans its active and inactive lists
using the hardware accessed bit in much the same spirit, and the same idea appears in
software caches that want LRU-like behaviour without a lock and a list update on every read.
