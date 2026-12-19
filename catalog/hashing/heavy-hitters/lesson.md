## The idea

Which tools does an agent call most, which error codes dominate a log, which addresses send the
most traffic? Counting every distinct item exactly needs a counter per item. The **heavy
hitters** problem asks only for the items that make up a large share of the stream, and it can be
solved with **k counters**, however many distinct items there are.

**Misra-Gries** keeps up to k (item, count) pairs, the table **Misra-Gries**. For each item of the
**stream**:

- if it has a counter, add one;
- otherwise, if a counter is free, give it to the item with count 1;
- otherwise **decrement every counter**, and free those that reach zero. The new item is not stored.

**Space-Saving** (the table **Space-Saving**) differs only in the last case: the newcomer takes
over the counter with the **smallest** count, adds one to it, and records the old count in
`over`, the part of its count that may belong to the items that held the counter before.

Both run side by side on the same stream here. At the end the table **counts** compares them with
the exact counts and with a [Count-Min sketch](../count-min-sketch/) of two rows of k counters, the
same memory. The stream is a fixed list of invented tool names and error codes; nothing is
measured from a real system.

## Why it works

**Misra-Gries.** A decrement round removes one occurrence from each of the k counters and drops
the new item: k + 1 occurrences of distinct items vanish together. The stream has n items, so
there are at most `n / (k + 1)` rounds (the variable `decrement rounds`). An item loses at most one
from its count per round, so its count is never more than its true count and at most `rounds` below
it. An item seen more than `n / (k + 1)` times cannot be cancelled away and **must** hold a
counter at the end: the cells marked *Heavy*.

In **Tool calls: two heavy hitters among many light ones**, n = 24 and k = 3, so the threshold is
24/4 = 6. `read` (9 times) and `edit` (7) are above it and hold counters at the end, with counts 5
and 3: each is 4 too low, the 4 decrement rounds.

**Space-Saving.** The counts always add up to n once every counter is in use, so the smallest is
at most `n / k`. A count is never too low (an item's true count is at most the count it inherited
plus its own occurrences) and at most `over` too high. An item that holds no counter was seen at
most as often as the smallest count, so every item seen more than `n / k` times holds one.
Space-Saving with k counters guarantees what Misra-Gries guarantees with k − 1.

The two failure modes show in the other inputs. In **No item above n/(k+1)**, every counter of
Misra-Gries is empty at the end: it promises nothing, correctly, since no item is heavy.
Space-Saving still names three items with counts 6, 5 and 5, but their `over` of 5, 4 and 4 says
each could have been seen only once. In **A burst of one error code at the end**, `E500` arrives
seven times in a row after eleven other codes. Misra-Gries counts it as 6 (true 7); Space-Saving
hands it a counter that already held 5 and reports 12, with `over` 5: somewhere between 7 and 12.

## Cost

| | Misra-Gries | Space-Saving | Count-Min (d × w) |
|---|---|---|---|
| Memory | k items and k counts | k items, counts and `over` | d × w counts, no items |
| Per item | O(1) with a hash map; a decrement round is O(k), paid for by the increments it undoes | O(1) with the "stream summary" bucket list or a heap | O(d) |
| Error | at most n/(k+1) below | at most n/k above | at most εn above, with probability 1 − δ |
| Keeps | every item above n/(k+1) | every item above n/k | no items: only estimates |

Here the counters are searched one by one, O(k) per item; real implementations find an item's
counter through a hash map. With k = 3 the Count-Min sketch has only three columns per row and
is very coarse: in the tool-call stream it reports both `read` (9) and `grep` (2) as 16. It also cannot list the heavy items, since it does not store them: it must be asked
about each one, so it is paired with a heap of candidates.

## Pitfalls

- **A count is not a frequency.** Misra-Gries counts are lower bounds and Space-Saving counts
  upper bounds. Report the interval, or verify the candidates in a second pass over the data.
- **False positives.** Both may hold items that are not heavy at all: `sed`, seen once, ends with
  a Space-Saving count of 7 in the tool-call stream. Only the guarantee for items above the
  threshold is firm.
- **The order matters to the counts but not to the guarantee.** The late burst gives quite different
  counts from the same items spread out; the bounds hold either way.
- **k sets the threshold.** To catch everything above 1% of the stream, Misra-Gries needs 99
  counters and Space-Saving 100.

## In practice

Misra and Gries published the algorithm in 1982; it was rediscovered as the "Frequent" algorithm
in 2002. Metwally, Agrawal and El Abbadi introduced Space-Saving in 2005, and it is usually the
more accurate of the two in practice. Both summaries can be **merged**: two sketches of parts of a
stream combine into a sketch of the whole with the same guarantee, which suits distributed
counting. They are used for top-k queries in stream processors and databases, for finding the
largest flows in network monitoring, and for the "most frequent values" statistics query planners
keep. With k = 1, Misra-Gries is the [Boyer-Moore majority vote](../../searching/boyer-moore-majority-vote/).
