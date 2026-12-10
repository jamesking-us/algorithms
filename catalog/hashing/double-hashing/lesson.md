## The idea

Open addressing keeps every key in the bucket array itself. When a key's first bucket is taken
it tries others, in an order called its **probe sequence**, until it finds the key or an empty
bucket. Linear probing always steps to the next bucket, so every key that lands in a crowded
stretch follows the same path and makes the stretch longer.

**Double hashing** gives each key its own step, from a second hash function:

    h1(k) = k mod m                 the first bucket tried
    h2(k) = 1 + (k mod (m − 1))     the step between tries
    probe i = (h1(k) + i × h2(k)) mod m

The Variables panel shows both hashes and, for each probe, the formula and the **sequence** of
buckets so far. In **Add keys, then look some up** (11 buckets), 28 starts at bucket 6, which
17 holds; its step is 9, so it tries 4 (taken by 4) and then 2, which is free. Looking up 52
starts at 8, steps by 3, and stops at the empty bucket 0.

## Why it works

Two promises make it correct.

**Every bucket gets a turn.** The step is never 0, because of the `1 +`, and it is less than m.
The table size m is prime, so the step shares no factor with it, and the sequence
`h1, h1 + h2, h1 + 2·h2, …` visits all m buckets before repeating. A key can always find a free
bucket if there is one. **A full table: every bucket is probed once** fills all 5 buckets and
then tries to add 35: its sequence `0, 4, 3, 2, 1` covers the whole table and the add is
refused. Had the step shared a factor with m, say step 2 in a table of 6, the sequence would
cycle through half the table and could miss a free bucket.

**No gaps before a key.** As in linear probing, every bucket on a key's sequence before the
bucket it is stored in holds a key or a tombstone, so a search that meets an empty bucket can
stop. Removal must not break that, so it leaves a **tombstone** (greyed). In **Remove leaves a
tombstone; a later add reuses it**, 5, 12 and 19 all start at bucket 5; 12, with step 1, is
stored in bucket 6, and removing it leaves a tombstone there. Looking up 54, which also starts at
5 with step 1, passes over the tombstone and goes on to 0 and then 1, which is empty. Adding 54
makes the same search, to be sure 54 is not further along, and then puts it in the tombstone.

The payoff is in **Five keys with the same home take five different paths**: 3, 14, 25, 36 and
47 all start at bucket 3, but their steps are 4, 5, 6, 7 and 8, so the second probe of each lands
somewhere different and each key is placed in at most two probes. Linear probing would have sent
them all along 3, 4, 5, 6, 7, the fifth key probing five buckets.

## Cost

| Operation | Average | Worst case |
|---|---|---|
| Contains, add, remove | O(1) | O(m) |

Double hashing behaves almost like ideal **uniform hashing**, where every probe is to a random
bucket. With load factor α, a search that finds its key examines about (1/α) ln(1/(1 − α))
buckets and one that does not about 1/(1 − α). At α = 0.9 that is 2.6 and 10, against 5.5 and
50.5 for linear probing. Tombstones count towards α, so a table that sees many removals must be
rebuilt now and then.

## Pitfalls

- **A step of 0.** The key would probe its first bucket forever. Hence the `1 +` in h2.
- **A step that shares a factor with the table size.** The sequence misses buckets and an add
  can fail with free buckets left. Use a prime m, or a power of two with an odd step.
- **A second hash that is a function of the first.** If h2 is computed from h1, keys that
  collide in h1 also share a step and follow the same path, which is linear probing again.
- **Emptying a bucket on removal.** Keys further along some sequence become unreachable; leave a
  tombstone.
- **Growing without a new prime.** Doubling a prime gives an even size, and both hashes change
  with the size, so every key must be rehashed.

## In practice

Double hashing is the textbook way to avoid the clustering of linear probing, and Knuth analyses
it in detail. In practice it is less common than its reputation suggests: each probe jumps to an
unrelated part of the table, which costs a cache miss, while linear probing's runs sit in
consecutive memory. Modern tables tend to choose linear probing or Robin Hood hashing, or
group-based designs such as SwissTable, and rely on a good hash function and a moderate load
factor to keep runs short. Python's dictionaries use a related idea: the probe sequence mixes in
more and more bits of the hash, so that keys sharing a first bucket soon go separate ways.
