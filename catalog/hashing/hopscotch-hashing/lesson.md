## The idea

Linear probing puts a key in the first free bucket after its home, however far along that
is, so a lookup may have to walk a long run. **Hopscotch hashing** sets a hard limit: every
key lies within **H** buckets of its home, its **neighbourhood**. A lookup reads those H
buckets and nothing else. Here H = 3, and the variables panel names the neighbourhood of the
key being handled: `12 mod 10 = 2: neighbourhood 2 to 4`.

Each bucket shows its key and the key's distance from home: `5: 2` is key 5, two buckets
past its home. The rule is that every distance is less than H.

An insert starts like linear probing and looks for the nearest free bucket. If that bucket
is inside the neighbourhood, the key goes there. If it is too far, the free bucket is
**hopped back**: among the H − 1 buckets just before it, find a key that could move into the
free bucket and still be within reach of *its own* home; move it, and the free bucket is now
where that key was, nearer. Repeat until the free bucket is inside the neighbourhood.

**The free bucket is 5 from home** shows two hops. Keys 2 to 6 fill buckets 2 to 6, each at
home. 12 belongs in bucket 2, but the nearest free bucket is 7, five away. Key 5 moves from
bucket 5 to 7, two from its home; then key 3 moves from 3 to 5, also two from its home; now
bucket 3 is free, one from 12's home, and 12 goes there.

## Why it works

The invariant is the rule: **every key is within H − 1 buckets of its home.** A lookup
relies on nothing else, so it reads at most H buckets, and those H are neighbours in memory:
on real hardware they usually sit in one or two cache lines.

A hop keeps the invariant because a key moves only if its new distance is still below H.
The search for a key to move goes from the furthest candidate to the nearest, so each hop
brings the free bucket back as far as possible. The free bucket moves back by at least one
bucket per hop, so the process ends: either the free bucket is inside the neighbourhood, or
no candidate can move.

Removal is simple. A key is deleted and its bucket emptied. Nothing needs to move, and no
tombstone is left, because a lookup never relies on a run of full buckets: it reads its H
buckets whatever is in them.

## Cost

| | Expected | Worst |
|---|---|---|
| Lookup, remove | O(1) | O(H) |
| Add | O(1) | O(n) to find a free bucket, then hops |
| Space | n buckets, plus H bits of bookkeeping per bucket in real tables | |

The lookup bound is what hopscotch is for: it holds at any load, and it holds for a failed
lookup too. Inserts cost more at high load, because the free bucket is further away and
needs more hops. Tables with H = 32 or 64 stay fast past 90% full.

## Pitfalls

- **No key can hop.** In **No key can hop**, the keys before the free bucket are all already
  at distance H − 1 or close to it: 24 is two from home in bucket 6 and 5 is two from home in
  bucket 7, so neither can move forward to bucket 8. The insert of 34 fails. A real table
  would grow and rehash; here, after 14 is removed, bucket 5 is free within 34's
  neighbourhood and 34 goes in.
- **Wrap-around.** Neighbourhoods run past the last bucket to the first, and so do the hops.
  In **Neighbourhoods that wrap**, the neighbourhood of 14 is buckets 6, 7 and 0; key 0 hops
  from bucket 1 to 2, and key 7 hops from bucket 7, over the end, to bucket 1.
- **Moving a key out of its own neighbourhood.** The candidate's distance after the move is
  its old distance plus the length of the hop, and that is what must stay below H. Checking
  only the new key's distance breaks the invariant for the key that moved.
- **Probing the wrong range.** A lookup must not stop at the first empty bucket, as linear
  probing does after a deletion. It reads all H buckets of the neighbourhood.

## In practice

Hopscotch hashing was published by Herlihy, Shavit and Tzafrir in 2008, with a concurrent
version in mind: a lookup touches one small, fixed region, which is easy to protect with a
lock or to read optimistically. Real implementations keep a bitmap of H bits in each home
bucket saying which of the following buckets hold its keys, so a lookup reads only those.
`tsl::hopscotch_map` is a widely used C++ implementation. Compare
[Robin Hood hashing](../robin-hood-hashing/), which bounds the *variance* of probe lengths
rather than their maximum, and [cuckoo hashing](../cuckoo-hashing/), which bounds lookups at
two buckets anywhere in the table.
