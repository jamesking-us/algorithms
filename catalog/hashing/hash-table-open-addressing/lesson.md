## The idea

Separate chaining hangs a list from every bucket. **Open addressing** has no lists: every key
lives in the bucket array itself, at most one key to a bucket.

A key's hash still names the bucket it belongs in, its **home**. The Variables panel shows it:
`27 mod 10 = 7`. If the home is already taken, the key goes in the next bucket along; if that
is taken too, the one after, wrapping round from the last bucket to the first. Trying buckets
one after another like this is **linear probing**.

A lookup walks the same path. It starts at the home bucket and moves right, comparing as it
goes, until it finds the key or reaches an empty bucket. On screen each bucket lights up as
it is examined. In **Add keys, then look some up**, 27 finds bucket 7 taken by 17 and settles
in bucket 8; looking for 18 later starts at 8, finds 27 there, moves on to 9, and stops
because 9 is empty.

## Why it works

The table keeps one promise: **every bucket between a key's home and the bucket the key is
stored in holds a key or a tombstone.** None of them is empty. So a search that starts at
the home and reaches an empty bucket has passed every place the key could be, and can stop.

- **Add** keeps the promise by putting the key in the first free bucket on its path.
- **Remove** could break it. In **Remove leaves a tombstone**, 12, 22 and 32 all have home 2
  and sit in buckets 2, 3 and 4. If removing 22 simply emptied bucket 3, the search for 32
  would stop there and wrongly report that 32 is missing. So the bucket is marked instead
  (greyed on screen) with a **tombstone**, which says "a key was here, keep going". Watch
  the lookup of 32 pass over it.
- **Add again** may reuse a tombstone. Adding 42 first walks the whole run, to be sure 42 is
  not already further along, and then goes into the first tombstone it passed.

A search only ends if there is an empty bucket to end at, and is only fast if there are
plenty. This table lets at most half of its buckets be used, counting tombstones, because a
tombstone lengthens a search exactly as a key does. Past that it doubles the buckets and
puts every key back. Tombstones are not copied: **Grow and rehash** goes from 4 buckets to 8
and then, with four keys and one tombstone, to 16, where every key is in its home.

## Cost

| Operation | Average | Worst case |
|---|---|---|
| Contains, add, remove | O(1) | O(n) |
| Grow | O(n), but rarely | O(n) |

The cost of an operation is the length of the run of used buckets it has to walk. Linear
probing makes runs grow: a run catches every key that hashes anywhere into it, and each one
it catches makes it longer. This is **primary clustering**. In **Clustering**, 23 and 33
collide; then 14, whose home is bucket 4, finds it taken by 33, a key that does not even
hash there, and is pushed along; 43 and 25 join the same run. Looking for 54, which is not
in the table, examines five buckets before reaching an empty one.

For a table that is a fraction α full, with keys spread evenly, a search that finds its key
examines about ½(1 + 1/(1 − α)) buckets and one that does not about ½(1 + 1/(1 − α)²). Half
full, that is 1.5 and 2.5. Nine tenths full, it is 5.5 and 50.5, which is why the load is
kept low.

## Pitfalls

- **Emptying a bucket on removal.** Every key stored beyond it on the same path becomes
  unreachable.
- **Adding at the first tombstone without finishing the search.** The key may already be
  further along the run, and would then be stored twice.
- **Not counting tombstones as used.** A table whose keys come and go fills with tombstones.
  Searches slow down, and once no bucket is empty a search for a missing key never ends.
- **Forgetting to wrap round.** The path from the last bucket continues at bucket 0.
- **Forgetting to rehash.** After a resize every key has a new home, as in chaining.
- **Keys that hash to neighbouring buckets.** They build a run as surely as keys that
  collide, so a hash function that maps similar keys to nearby buckets hurts more here than
  with chaining.

## In practice

Python's `dict` and `set` use open addressing, with a probe sequence that jumps around the
table rather than only stepping to the next bucket, and with tombstones for removed keys. Rust's
`HashMap` and Abseil's `flat_hash_map` for C++ are open-addressing tables as well. Java's
`HashMap` uses chaining, but its `IdentityHashMap` uses linear probing.

Linear probing remains popular despite clustering because neighbouring buckets are
neighbouring memory, which the processor's cache handles well. Quadratic probing and double
hashing choose the next bucket differently to break runs up, and some linear-probing tables
avoid tombstones altogether by shifting later keys back when one is removed.
