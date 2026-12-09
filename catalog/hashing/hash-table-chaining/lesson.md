## The idea

To find a key in a list you have to look through the list. A hash table avoids the search by
**computing** where the key must be. A **hash function** turns the key into a bucket number,
and the key is stored in that bucket and nowhere else.

Here the hash function is the remainder after dividing by the number of buckets, shown in
the Variables panel each time it is used: `17 mod 8 = 1` sends 17 to bucket 1.

Two keys can land in the same bucket: a **collision**. With **separate chaining** each
bucket holds a short list, the chain, of every key that hashed to it. On screen the chains
hang below the row of buckets.

## Why it works

A key can only ever be in the bucket its hash names. So every operation looks at one bucket
and ignores all the others:

- **Contains:** hash the key, then compare it with each entry in that one chain.
- **Add:** the same search first, so that a key is never stored twice, then append.
- **Remove:** the same search, then take the entry out of the chain.

How long is a chain? If the hash function spreads keys evenly, a table with n keys and m
buckets has chains of average length n / m. This ratio is the **load factor**. Keep it below
a fixed bound and chains stay short however many keys are stored.

That is what **Grow and rehash when too full** shows. When there are more keys than buckets,
the table doubles its buckets. Every key must then be hashed again, because the remainder
changes when the divisor does: watch keys that shared a bucket separate.

## Cost

| Operation | Average | Worst case |
|---|---|---|
| Contains, add, remove | O(1) | O(n) |
| Grow | O(n), but rarely | O(n) |

The worst case is every key in one bucket, which makes the table a linked list.
**Collisions** shows the beginning of it: 3, 10, 17 and 24 all leave remainder 3 when divided
by 7. Growing costs O(n) but happens only after the table has doubled in size, so spread
over all the additions it adds a constant to each one.

## Pitfalls

- **A poor hash function.** Remainder-by-table-size is fine for keys with no pattern and bad
  for keys that share a factor with the table size. Real tables scramble the key first.
- **Forgetting to rehash.** After a resize, a key left in its old bucket can no longer be
  found.
- **Changing a key while it is in the table.** Its hash changes and the entry is stranded in
  the wrong bucket.
- **Relying on order.** A hash table has no meaningful order, and the order changes when it
  grows. (This project forbids iterating a hash table in traced code for that reason.)
- **Adversarial keys.** Someone who knows the hash function can send keys that all collide.
  Libraries defend against this with a random seed per process.

## In practice

`std::unordered_set` and `std::unordered_map` use separate chaining. Java's `HashSet` and
`HashMap` do too, and convert a long chain into a balanced tree so the worst case becomes
O(log n). Python's `dict` and `set` and C#'s `Dictionary` use other collision strategies;
see open addressing.
