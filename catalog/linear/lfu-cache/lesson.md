## The idea

A cache of fixed capacity has to decide what to throw out when it is full. An LRU cache
throws out the key that has gone longest without being used. An **LFU cache** throws out the
key that has been **used least often**, and if several keys tie on that count, the least
recently used of them. The bet is different: a key asked for many times is worth keeping
even if it has not been asked for lately.

Two structures work together, and both are on screen:

- A **hash table** (left) finds a key at once. Each entry reads `key: value`. Beside it,
  each entry also keeps the key's count of uses and a reference to the key's node.
- A set of **doubly linked lists** (right), one for every number of uses. The list headed
  `×1` holds the keys used once, `×2` the keys used twice, and so on. Each list runs down
  the screen along its `newer` links, from the least to the most recently used key of that
  count, and every node also links back to the one above it.

The variable `least uses` is the smallest count of any cached key: the list to evict from.

- **Get:** look the key up. On a miss there is nothing to do. On a hit, take the key's
  node out of its list, wherever it is in it, and append it to the next list up: from
  `×2` to the bottom of `×3`, say. Return the value.
- **Put:** if the key is cached, change its value and count a use, exactly as a get does.
  Otherwise, if the cache is full, evict the first key below the header of the
  `least uses` list; then add the new key at the bottom of `×1` and set `least uses` to 1.

## Why it works

Each list holds exactly the cached keys with that count, oldest use first. A key only ever
joins a list at the bottom, at the moment it is used, so **the key right under a header is
always the least recently used key of that count**. Evicting it takes no search.

The new key starts at one use, so it is always among the least used. That is why the
eviction happens **before** the new key goes in: done after, the new key would evict
itself. It is also why `least uses` is so cheap to keep right. A new key resets it to 1.
A use can only raise it, and only when the key moved up was the last one in the
`least uses` list; then the smallest count is one more, because that key now sits in the
next list. An eviction is always followed by an insertion, which resets it to 1 again.

**A scan of new keys cannot push out a key used often** shows the reason to choose LFU. Key
1 is read three times, then 2, 3 and 4 arrive in a cache of three. When 4 arrives, 1 is the
least recently used key, and an LRU cache would evict it. Here 1 sits alone in `×3`, and
the victim is 2, the older of the two keys in `×1`. The get that follows finds 1 still
cached.

**Equal counts: the least recently used goes, and then a newcomer** shows the tie-break.
Keys 1, 2 and 3 are each read once more, in the order 2, 1, 3, so all three are in `×2`
with 2 directly under the header. Key 4 evicts 2. Key 5 then evicts 4: as the only key used
once, the newcomer is the first in line.

**Put on a cached key: change its value and count a use** also shows two keys sharing a
bucket. Keys 2 and 7 both hash to bucket 2; the table finds each by walking the bucket's
short chain, and the node reference in the entry leads straight to the right list.

## Cost

| Operation | Average | Worst case |
|---|---|---|
| Get, put (including an eviction) | O(1) | O(n) |

The table lookup is O(1) on average. Moving a node from one list to the next is a fixed
number of link changes: unlink it from its neighbours, which it knows through its own two
links, and link it in after the last node of the next list, which is kept for every list.
The worst case comes only from the hash table, when many keys share a bucket.

Space is O(capacity) for the entries and nodes, plus one header for every count reached so
far. This version keeps those headers for good, which is simple to watch; a version for
real use keeps a hash map from count to list and drops a list when it empties, so that the
space stays O(capacity) however long the cache runs.

## Pitfalls

- **Keys that were popular once never leave.** In **A key popular long ago is never
  evicted: each newcomer goes instead**, key 1 is read three times and never again. In a
  cache of two, every later key arrives with one use, is evicted by the next, and misses
  when it is asked for. The cache is half full of history. Practical LFU caches age the
  counts, for example by halving them all from time to time.
- **New keys are evicted too soon.** A key that will be popular has to survive its first
  few uses, and in a full cache it is the first candidate from the moment it arrives.
- **Ties need an order.** Keeping the keys of each count in a set, or overwriting a slot,
  loses which one was used least recently. The lists keep that order for free.
- **Evicting after inserting.** The new key, at one use, would be chosen and evicted at
  once.
- **Forgetting that a put on a cached key is a use.** Counting only gets makes keys that
  are written often look idle.

## In practice

None of the eight languages' standard libraries has an LFU cache. The constant-time
construction shown here, with a list for each count, was described by Shah, Mitra and
Matani in 2010; before it, LFU caches usually kept their keys in a heap ordered by count,
at O(log n) per operation.

Pure LFU is rare in production because of the pitfalls above. Redis offers
`allkeys-lfu` and `volatile-lfu` eviction policies that keep a small logarithmic counter in
each key and let it decay over time. Caffeine, the widely used Java cache library, uses
W-TinyLFU: it estimates how often keys are used with a Count-Min sketch whose counts are
periodically halved, and admits a new key only if it looks more popular than the one it
would evict, while a small LRU window gives new keys a chance to prove themselves.
