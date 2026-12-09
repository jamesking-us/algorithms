## The idea

A hash table that doubles when it fills up stalls while it rehashes every key. **Linear
hashing** grows by one bucket at a time, and each time it rehashes the keys of just one
bucket. It needs no directory either: where a key lives is worked out from two numbers.

On screen is one row of buckets, each holding up to two keys; a third key and beyond hang
below as the bucket's **overflow chain**. The table starts with N = 2 buckets in use, and
the buckets to the right are room it has not used yet. The variables panel shows the
**level** and the **split pointer**, and the bucket at the pointer is coloured as **next to
split**.

In round `level` the hash is `key mod (N * 2^level)`. The rule for growing is:

- **Whenever an insert overflows a bucket, split the bucket at the split pointer**, which is
  usually *not* the one that overflowed. Its keys are rehashed with the next round's hash,
  `key mod (2 * N * 2^level)`, which sends each of them either back to the same bucket or to
  one new bucket at the end of the table. Then the pointer moves on by one.
- When the pointer has passed every bucket of the round, the table has doubled: the level
  goes up by one and the pointer goes back to 0.

**Bucket 1 overflows but bucket 0 splits** shows the surprise. 1, 3 and 5 all go to bucket 1,
and 5 starts an overflow chain. The pointer is at 0, so bucket 0 is split, into buckets 0 and
2, and bucket 1 keeps its chain. When 7 overflows bucket 1 again, the pointer has reached it:
1, 3, 5 and 7 are rehashed mod 4, 3 and 7 move to the new bucket 3, and the chain is gone.

## Why it works

The invariant is: **buckets before the split pointer have been split this round, and the
others have not.** So a key is found in two steps. Compute `h = key mod (N * 2^level)`. If
`h` is before the pointer, that bucket has been split, and the key is in `key mod (2 * N *
2^level)` instead, either `h` itself or `h + N * 2^level`. The panel shows both steps:
`22 mod 2 = 0, already split: 22 mod 4 = 2`. **A split bucket is addressed by the next
round's hash** sends 2, 6 and 10 to bucket 0; when 10 overflows it, bucket 0 splits and all
three move to bucket 2, because each is 2 mod 4. A lookup for 6 then computes 6 mod 2 = 0,
sees that bucket 0 is already split and goes to 6 mod 4 = 2.

Splitting in a fixed order is what makes the two-step address possible. The cost is that the
bucket that overflowed may wait: in the same input, 14 overflows bucket 2, bucket 1 is split
instead, and bucket 2 keeps four keys, two of them on its chain, until the pointer comes round
to it in the next round.

## Cost

| | Expected | Worst |
|---|---|---|
| Lookup | O(1) | the length of an overflow chain |
| Insert | O(1), plus at most one split | the same |
| Space | O(n) | |

Each split rehashes one bucket, so the work of growing is spread evenly over the inserts.
Overflow chains are short on average because every bucket is split once per round, and the
number of buckets keeps pace with the number of keys. **Thirteen keys: from 2 buckets to 7**
ends with seven buckets in use and thirteen keys; only bucket 3, holding 11, 19, 7 and 3,
still has a chain, and it is next in line to split.

## Pitfalls

- **Splitting the bucket that overflowed.** That breaks the rule that tells a lookup which
  hash to use. Linear hashing splits in order, whatever overflowed.
- **Forgetting the second hash in a lookup.** A key whose first hash is before the pointer
  is in a bucket placed by the next round's hash.
- **Keys that keep agreeing.** If many keys are equal mod 2^k for large k, splits do not
  separate them and their chain grows. A good hash function prevents this.
- **Choosing when to split.** This version splits on every overflow. Many implementations
  instead split when the load factor (keys per bucket) passes a threshold, which gives better
  control of space.

## In practice

Linear hashing was invented by Witold Litwin in 1980 for files and database indexes.
Berkeley DB's hash access method is built on it, and PostgreSQL's hash indexes follow the
same design. In memory, the same idea suits tables that must never pause for a full rehash.
Compare [extendible hashing](../extendible-hashing/), which splits exactly the page that
overflowed but needs a directory to find it.
