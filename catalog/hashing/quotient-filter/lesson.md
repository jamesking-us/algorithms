## The idea

A quotient filter answers "have I seen this item?" with either **definitely not** or **probably
yes**, like a Bloom filter, but it stores a short **fingerprint** of each item in a compact hash
table instead of setting scattered bits.

Each item is hashed to a fingerprint of q + r bits, shown in the Variables panel. The top q bits
are the **quotient**, which picks a home slot among 2^q slots; the low r bits are the
**remainder**, which is the only thing stored. Here q = 3 and r = 4: eight slots, four bits of
remainder each. In **Remainders with the same home form a run and push others along**, cat's
fingerprint is `010 0000`, so remainder 0 goes into slot 2.

The quotient is never stored. It is recovered from where a remainder sits, and three bits per
slot, the first three rows of the table, make that possible:

- **occupied**: some fingerprint has this slot as its home (it describes the slot, not its
  contents);
- **continuation**: this remainder belongs to the same run as the one before it;
- **shifted**: this remainder is not in its home slot.

All remainders with the same home form a **run** in consecutive slots, and runs are kept in the
order of their homes. Runs that touch form a **cluster**, which starts at a slot whose remainder
is in its home (shifted clear).

## Why it works

To find the run for home slot h, walk left from h to the start of its cluster, then walk right
counting runs: each set occupied bit from the cluster start up to h is one run to pass, and
each run ends where continuation is clear again. The panel shows the **cluster start** and
**run start** it finds, and the slots of the run are highlighted.

In **Remainders with the same home form a run and push others along**, elk and bat also have
home 2. They join the end of cat's run in slots 3 and 4, pushing dog's remainder from slot 3 to slot 5, where it is marked shifted. When ant (home 3)
arrives, the search starts at the cluster start, slot 2, skips the run of home 2, and finds that
home 3's run now begins at slot 5. Nothing about dog was lost when it moved: slot 3's occupied
bit still says "home 3 has a run", and the counting finds where it went.

In **A new run in the middle of a cluster shifts the runs after it**, dog's home 3 has no run
yet, but slots 2 to 4 are taken. The new run belongs after the run of home 2, at slot 4, so pig
moves along to slot 5. **A cluster that wraps from the last slot to the first** shows that the
table is circular: owl, swan and ram all have home 7, so the run spills into slots 0 and 1, and
hog, home 0, gets its run at slot 2.

A lookup can only be wrong one way. If the item was added, its remainder is in its home's run.
If its home's occupied bit is clear, or the run lacks the remainder, it was **definitely not**
added, as for rat and wolf in **Definitely not, probably yes, and a false positive**. But seal
has exactly the same 7-bit fingerprint as owl, so the filter cannot tell them apart and answers
**probably yes**: a false positive.

## Cost

| Operation | Expected | Worst case |
|---|---|---|
| Lookup, insert | O(1) | O(2^q) (one cluster) |
| Space | r + 3 bits per slot | |

With 2^q slots filled to load factor α, clusters stay short while α is below about 0.75, so
operations touch a few neighbouring slots, usually in one or two cache lines. The false-positive
rate is about α / 2^r: each extra remainder bit halves it. With r = 4 that is high, which is why
**Definitely not, probably yes, and a false positive** finds one so easily; real filters use r
of 8 to 16.

## Pitfalls

- **The occupied bit belongs to the home slot, not to the remainder in it.** Moving a remainder
  must not move the occupied bit; that is how a shifted run is still found.
- **Forgetting that the table wraps.** Walking left past slot 0 or right past the last slot must
  continue at the other end, as in **A cluster that wraps from the last slot to the first**.
- **Letting the filter fill up.** Clusters grow quickly beyond α ≈ 0.75 and inserts must shift
  long stretches; resize before then.
- **Too few remainder bits.** The fingerprint is only q + r bits, so false positives cannot drop
  below 1 in 2^(q+r) per item, however good the hash is.
- **Deleting an item that was never added.** Deletion removes a matching remainder, which may
  belong to a different item with the same fingerprint, and that item would then give a false
  negative.

## In practice

Quotient filters were designed for filters too big for memory: unlike a Bloom filter, whose
probes land anywhere, a lookup touches one contiguous stretch, which suits disks and SSDs. They
also support deletion, can be merged like sorted lists, and can be resized by taking bits from
the remainder into the quotient. Their descendants, the rank-and-select quotient filter and the
counting quotient filter, replace the three bits with occupancy and run-end bit vectors that can
be searched with fast bit instructions; they are used in genome analysis tools such as Squeakr.
Cuckoo filters offer a similar trade-off with simpler code and are a common alternative.
