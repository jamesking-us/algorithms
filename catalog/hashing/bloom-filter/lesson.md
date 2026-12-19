## The idea

A hash set stores its keys, so it needs memory for every one of them. A **Bloom filter**
stores no keys at all. It is an array of m bits, all 0 to begin with, and k hash functions
(here k = 3), each of which turns a key into a position in the array.

- **Add** a key: set its k bits to 1.
- **Query** a key: look at its k bits. If any of them is 0, the key was **definitely not**
  added, because adding it would have set that bit. If all are 1, it was **probably** added.

"Probably", because those bits may have been set by other keys. A Bloom filter trades
certainty for space: it can say "yes" wrongly, but never "no" wrongly.

On screen the bits are 13 bars, tall for 1 and short for 0. The labels `h1`, `h2` and `h3`
sit under the three bits of the word being handled, and the Variables panel lists them.

## Why it works

Bits are only ever set, never cleared. So **every bit of every added key is 1, for good.**
That is the whole argument for "definitely not": a 0 among a key's bits proves the key was
never added. In **Add three words, then query**, "hen" has bits 4, 12 and 0. Bits 4 and 12
are 1, set by "cat" and "dog", but bit 0 is 0, and that single 0 settles it.

The converse does not hold. In **A false positive**, "cat" sets bits 8, 6 and 4, "dog" sets
12, 8 and 10, and "bee" sets 1, 5 and 6. The last query is "rat", whose bits are 6, 1 and
12: one set by "cat" and "bee", one by "bee", one by "dog". All three are 1, so the filter
answers "probably added", and it is wrong. "rat" was never added. That query is the false
positive.

## Cost

| Operation | Time | Space |
|---|---|---|
| Add, query | O(k) | m bits in total |

An operation computes k hashes and touches k bits, however many keys have been added, and
a query can stop at the first 0 bit it sees. The space is m bits whatever the keys are and
however long they are, because the keys are not stored.

What the saving costs is false positives, and their rate depends on how full the array is.
After n keys, a bit is still 0 with probability about e^(−kn/m), so a key that was never
added is reported present with probability about (1 − e^(−kn/m))^k. The best k is about
(m/n) ln 2. With 10 bits per key and k = 7 the rate is a little under 1%.

**Too many words for 13 bits** shows the other end of the scale: six words set 11 of the 13
bits, and of the five queries, none for a word that was added, three ("ram", "eel" and
"rat") are answered "probably".

## Pitfalls

- **Treating "probably" as "yes".** A positive answer has to be confirmed against the real
  data wherever a wrong one would matter.
- **Trying to remove a key.** Clearing its bits may clear bits that other keys share, and
  then the filter would deny keys that were added.
- **Making the array too small.** Once most bits are 1 the filter says "probably" to almost
  everything. It cannot be enlarged afterwards as a hash table can, because the keys needed
  to refill it were never kept.
- **Hash functions that are not independent.** If two of them always agree, k is really
  smaller than it looks. The three functions here differ only in their multiplier, and
  their lowest bit is always the same: it is the parity of the sum of the letters. With an
  even number of bits, a word's three positions would be all even or all odd, which is why
  the inputs use 13. Real filters use hash functions that mix every bit.
- **Asking it for the keys.** It cannot list them or count them.

## In practice

A Bloom filter goes in front of something slow. Storage engines such as RocksDB, Cassandra
and HBase keep one per data file, so that a lookup can skip the files that definitely do
not hold the key without reading them from disk.

None of the eight standard libraries includes one. Guava's `BloomFilter` is a widely used
Java implementation, and its query method is named `mightContain` for the reason above.

Real implementations rarely compute k unrelated hashes. Two hash values a and b are enough:
taking a + i·b for i = 0, 1, …, k − 1 gives k positions that work as well in practice. A
**counting Bloom filter** replaces each bit with a small counter so that keys can be
removed.
