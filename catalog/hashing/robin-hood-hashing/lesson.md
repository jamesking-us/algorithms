## The idea

Linear probing is unfair. A key that arrives early sits in its home bucket for ever; a key
that arrives late into a crowded stretch may be pushed six or seven buckets along, and every
lookup of it pays for that walk.

**Robin Hood hashing** shares the walking out. Each key is stored with one extra number: its
**distance from home**, how many buckets past its home bucket it had to go. On screen it is
the number after the colon: `21: 2` is key 21, two buckets from home. An arriving key probes along exactly as in linear probing,
counting its own distance as it goes. Whenever it meets a resident that is *nearer* its home
than the arrival is by now, the two change places: the arrival takes the bucket, and the
resident is picked up and carried on to the next bucket, one further from its home than it
was. The key that is "rich" in closeness gives way to the "poor" one.

**Take from the rich** shows it. 20, 30 and 40 share home 0 and fill buckets 0 to 2; 21, 31
and 22 follow. Then 50 arrives with home 0. By bucket 3 it is 3 from home, and the key there,
21, is only 2 from its own: 50 takes the bucket, and 21 moves on, pushing 22 on in its turn.

## Why it works

The swaps keep one promise, stronger than linear probing's: **along any run of keys, the
homes are in order.** A key whose home is earlier is never stored after a key whose home is
later. An arrival only overtakes residents that are at least as far from home as it is, which
are exactly the ones whose homes are no later than its own.

Three things follow from that order.

- **Nobody is far from home.** Plain linear probing would leave the same seven keys of *Take
  from the rich* with the same total distance, 17, since a swap moves one key a step nearer
  and another a step further. But it would leave 50 alone six buckets out. Here the worst is
  four. The average lookup is unchanged; the unlucky lookup is much better.
- **A search can give up early.** In **A search that stops early**, 41 is looked for from
  bucket 1. At bucket 4 it would be 3 from home, and the resident, 14, is at distance 0. If
  41 were in the table it would have taken this bucket from 14 on its way in, so it cannot be
  further on, and the search stops without reaching an empty bucket.
- **Removal needs no tombstones.** In **Remove by shifting back**, deleting 21 leaves a hole,
  and every key after it that is not already at home moves one bucket back, its distance
  dropping by one. The shift stops at an empty bucket or at a key with distance 0, which has
  nowhere better to be. The table is left exactly as if 21 had never been added.

## Cost

| | Expected | Worst |
|---|---|---|
| Add, contains, remove | O(1) | O(n) |
| Space | one small distance per bucket | |

The expected probe count is the same as for linear probing at the same load, because the
total distance is the same. What changes is the spread: the distances bunch tightly round
their average instead of trailing off into a few very long walks, and an unsuccessful search
stops after about an average walk instead of running to the end of the cluster. That is why
these tables are often run fuller than plain linear probing would tolerate.

An add may carry several keys in turn, each a write. A remove shifts the rest of the run.
Both are short and touch neighbouring buckets, which a processor's cache handles well.

## Pitfalls

- **Comparing the wrong distances.** The swap test is the resident's distance against the
  arrival's distance *at this bucket*, not against where the arrival started. After a swap
  the carried key continues with its own stored distance plus one.
- **Swapping on a tie.** With equal distances the arrival moves on. Swapping would still be
  correct, but every tie would cost a write and keys that arrived first would be shuffled
  for nothing.
- **Forgetting the table can be full.** With every bucket taken, the carried key would go
  round for ever. **A small table** fills all five buckets and the sixth add is refused; a
  real table grows well before then.
- **Leaving a hole on removal.** Emptying the bucket and stopping breaks the early-stop
  rule and the reach-an-empty-bucket rule at once. Shift back, or use tombstones that carry
  a distance.
- **Storing the distance in too few bits without a cap.** Implementations that give it one
  byte must grow the table when a distance would overflow.

## In practice

Rust's standard `HashMap` was a Robin Hood table for years before it moved to a SwissTable
design, and several widely used C++ maps (`robin_hood::unordered_map`, `tsl::robin_map`,
`ska::flat_hash_map`) are built this way. The appeal is predictable lookups in one flat
array at high load.

The stored distance is cheap to keep: many tables hold it in the spare bits of a cached
hash, or recompute it from the hash on demand. Compare it with
[open addressing](../hash-table-open-addressing/), which uses the same buckets and the same
probe path but needs tombstones, and with [chaining](../hash-table-chaining/), which never
moves a key once it is stored.
