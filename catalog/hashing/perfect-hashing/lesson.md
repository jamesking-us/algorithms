## The idea

When the set of keys is known in advance and never changes (the keywords of a language, the
words of a dictionary, the routes of a server), a hash table can be built with **no
collisions at all**, so every lookup reads one slot. The scheme of Fredman, Komlós and
Szemerédi (**FKS**, 1984) does this in linear space, and its lookups read exactly two places.

It is built in two levels, all from one family of hash functions,
`h(x) = ((a·x + b) mod 101) mod m`, with a and b drawn at random (keys must be below the
prime 101).

1. **First level.** Draw one hash with m = n, the number of keys, and put each key in its
   bucket, chaining as in an ordinary hash table: the **first level** row on screen. Some
   buckets get several keys, some none.
2. **Second level.** A bucket with b keys gets its own table of **b² slots** and its own hash
   with m = b², drawn again and again until its b keys land in b different slots. All these
   small tables sit side by side in one array, the **second level**: slot `3.1` is slot 1 of
   bucket 3's table. The table in the middle records, for each bucket, its number of keys,
   its number of slots, its a and b, and how many draws it took.

A lookup hashes the key with the first-level function to find its bucket j, reads a and b
from row j, hashes again to find one slot, and compares. Two reads, whatever the keys are.

## Why it works

Two probabilistic facts, both from the universal family's promise that two different keys
collide with probability at most 1/m:

- **A table of b² slots for b keys is collision-free at least half the time.** There are
  b(b − 1)/2 pairs of keys, each colliding with probability at most 1/b², so the expected
  number of colliding pairs is below 1/2, and by Markov's inequality the chance of any
  collision is below 1/2. So the expected number of draws per bucket is at most 2. In
  **Second-level tables that collide**, bucket 1 holds 12, 37 and 81 in nine slots: the
  first two draws send 81 onto 12, and the third works. Bucket 3's first draw puts 58 and 64
  in the same slot, and its second does not.
- **The squares add up to O(n).** With n buckets for n keys, the expected sum of b² over the
  buckets is less than 2n. So again with probability at least 1/2 the sum is at most 4n, and
  the first-level hash is redrawn until it is. In **Keys ten apart**, the first draw puts five
  of the six keys in bucket 1: 25 + 1 = 26 slots, more than 4 · 6 = 24, so it is drawn again,
  and the second draw spreads them out to a total of 8.

## Cost

| | Time | Space |
|---|---|---|
| Build | O(n) expected | |
| Lookup | O(1) worst case: two reads | |
| Total | | at most 4n second-level slots, plus 2 numbers per bucket |

The guarantee on lookups is worst case, not expected: once built, no lookup ever probes
more than one slot. In **Six keys**, every table works first time and the second level has
10 slots for 6 keys. A lookup for 50 reaches bucket 3, reads its a and b, and finds 37 in the
one slot where 50 could be: a certain "no" after one comparison.

## Pitfalls

- **It is static.** Adding a key can make a second-level table collide, and then that table
  must be rebuilt; enough additions force a new first level. Dynamic versions exist (dynamic
  perfect hashing, by Dietzfelbinger and others) but are rarely used.
- **Keys must be below the prime.** The universal family `((a·x + b) mod p) mod m` only
  promises its 1/m collision bound for keys smaller than p.
- **Empty buckets still cost a row.** A key whose first-level bucket is empty is rejected
  without touching the second level, as 60 is in **Second-level tables that collide**.
- **Using b slots instead of b².** With only b slots, a collision-free hash is exponentially
  unlikely; the square is what makes random retries cheap.

## In practice

FKS is the textbook proof that static dictionaries need only linear space and constant
lookup time. Practical **minimal perfect hash functions**, which give n keys exactly n slots
in a few bits per key, follow the same idea of hashing into buckets and then choosing a
per-bucket parameter: CHD, PTHash and RecSplit are examples. GNU `gperf` generates perfect
hash functions for keyword tables in compilers, and libraries such as Rust's `phf` build them
at compile time for constant maps.
