## The idea

Every hash table so far promises a fast lookup *on average*. Chaining may walk a long chain;
linear probing may walk a long run. **Cuckoo hashing** promises it always: a lookup reads at
most two buckets, whatever was inserted and in whatever order.

It keeps **two tables** and **two hash functions**. On screen the first table is the upper
row of buckets and the second the lower row. Each key has one **home** in each: here
`h1 = key mod n` names its bucket in the first table and `h2 = (key div n) mod n` its bucket
in the second, where `n` is the number of buckets in a table. The variables panel shows both
for the key being handled. The rule is that a key is always in one of its two homes, and
nowhere else. So `contains` looks in two buckets and is done. **A lookup reads at most two
buckets** shows the cases: 23 is found in its first home; 13 is not there (23 is) but is in
its second; 38 finds other keys in both of its homes and 40 finds both empty, and each of
those is a certain "no" after two reads.

The work moves to the insert. A new key goes into its first home. If another key is there,
that key is pushed out, as a cuckoo chick pushes the other eggs out of the nest, and goes
to its own *other* home, pushing out whatever is there, and so on until a pushed key lands
in an empty bucket. In **A chain of evictions that ends**, adding 21 pushes 11 to the second
table, which pushes 13 back to the first, which pushes 23 to the second, where bucket 4 is
free. Three residents moved to make room for one arrival, and every key is still in one of
its two homes.

## Why it works

The invariant is the rule itself: **each key is in one of its two homes.** A lookup relies on
nothing else. An insert keeps it because a key is only ever moved from one of its homes to
the other.

Whether an insert can succeed is a question about a graph. Take every bucket of both tables
as a node, and every key as an edge joining its two homes. Placing the keys means giving
each edge one of its two ends, with no node used twice. That is possible exactly when no
connected piece of the graph has more edges than nodes. A chain of evictions is a walk along
edges looking for a node that is still free.

**Three keys share both homes** is the smallest piece with too many edges: 11, 36 and 61 all
have homes 1 and 2, so three keys compete for two buckets. Watch them chase each other
round. No order of moves can work, and the insert would never end, so it counts its
placements and gives up after a fixed number (six here). Then it **rebuilds**: both tables
are doubled, which changes `n` and with it both hash functions, and every key is placed
again. With ten buckets the three keys no longer collide in both tables.

If the tables are less than half full and the hash functions spread keys well, pieces with
too many edges are rare, chains are short, and an insert takes constant expected time with
the occasional rebuild paid for by the many cheap inserts before it.

## Cost

| | Expected | Worst |
|---|---|---|
| Contains, remove | O(1) | O(1): two buckets |
| Add | O(1) amortised | O(n) when it rebuilds |
| Space | more than 2 buckets per key | |

The two reads of a lookup are independent of each other, so hardware can issue them at once.
That is the appeal: a bound on the slowest lookup, not just on the average one.

The price is space and a fussier insert. With one key to a bucket, the tables must stay
under half full between them or inserts start to fail often. Real tables put four or eight
keys in each bucket, which lets them run above 90% full with the same two-bucket lookup.

## Pitfalls

- **No limit on the moves.** A cycle like the one above runs for ever. Every implementation
  bounds the chain, usually at a small multiple of log n, and rebuilds when the bound is hit.
- **Rebuilding with the same functions.** Keys that share both homes share them again. The
  rebuild must change the hash functions: here growing does that, and a real table picks new
  random seeds. The rebuild can fail too, so it is a loop, as in the code.
- **Hash functions that agree.** If `h2` is computed from `h1`, keys that collide in one table
  collide in the other and the scheme degenerates. Here `h1` and `h2` are different digits of
  the key written in base n, which is enough for a demonstration; in practice use two
  independently seeded functions of the whole key.
- **Checking one home before inserting.** The key may already be in its second home. Look in
  both, or the set ends up with the key twice.
- **Tombstones.** None are needed. **A removal** just empties the bucket: no lookup ever walks
  past a bucket, so a hole cannot hide anything.

## In practice

Cuckoo hashing is used where a slow lookup is not acceptable: packet forwarding tables in
switches and routers (DPDK's hash library is a bucketed cuckoo table), in-memory caches such
as MemC3's reworking of memcached, and hardware lookup tables. The **cuckoo filter** applies
the same two-homes idea to short fingerprints and does the job of a
[Bloom filter](../bloom-filter/) while also supporting deletion.

Practical variants add a small *stash* for the rare key that cannot be placed, which makes
rebuilds far less frequent, and search for the shortest chain breadth-first before moving
anything. Compare with [Robin Hood hashing](../robin-hood-hashing/), which also moves
residents on insert but keeps one table and bounds the lookup only in expectation, and with
[open addressing](../hash-table-open-addressing/), which never moves a key.
