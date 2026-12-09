## The idea

A **cache** keeps the results of slow work so they need not be fetched or computed again.
Memory is limited, so a cache has a fixed capacity, and when it is full something has to go.
An **LRU cache** throws out the **least recently used** key: the one that has gone longest
without being read or written. The bet is that what was used a moment ago will be used
again soon.

Two structures work together, and both are on screen:

- A **hash table** (top) finds a key at once. Each entry reads `key: value`.
- A **doubly linked list** (below) has one node for every key in the cache and keeps them
  in order of use. `head` marks the most recently used key and `tail` the least.

Each table entry also holds a reference to its key's node. That reference is what joins the
two structures: once the table has found a key, its node is in hand without searching the
list.

- **Get:** look the key up in the table. On a miss there is nothing to do. On a hit, move
  the key's node to the head and return the value.
- **Put:** if the key is already cached, change its value and move its node to the head.
  Otherwise add an entry and a new node at the head; if that makes one key too many, read
  the key in the tail node, remove that key's entry from the table, and release the node.

## Why it works

The list always holds exactly the keys that are in the table, and **following `next` from
`head` visits them from the most to the least recently used.** Every operation that uses a
key ends by putting that key's node at the head, which keeps this true. So the node at the
tail is always the right one to evict, and finding it takes no search.

**A get makes its key the most recent** shows the effect. Keys 1, 2 and 3 are cached in that
order, so 1 is at the tail. Reading 1 moves it to the head, and when 4 arrives it is 2 that
is evicted. The lookups that follow confirm it: 2 is a miss, 1 is a hit.

Moving a node is why the list is linked in both directions. To take a node out, the node
before it must be pointed at the node after it, and the node after it back at the node
before. With a `prev` link both neighbours are known, and the whole move is at most five
link changes however long the list is. Read the order of use by following the `next`
arrows from `head`: only links change, and a box that has been moved may be drawn away from
its place in that order.

The node stores the key so that eviction can work backwards. It starts from the tail node,
with no idea which table entry belongs to it; the key in the node is what finds the entry.
Watch the tail node being read just before its entry leaves the table.

## Cost

| Operation | Average | Worst case |
|---|---|---|
| Get, put (including an eviction) | O(1) | O(n) |

The table lookup is O(1) on average and the list work is a fixed number of link changes.
The worst case comes only from the hash table, when many keys share a bucket. Space is
O(capacity): an entry and a node with two links for every cached key.

Either structure alone is too slow. A list by itself needs O(n) to find a key. A table by
itself, with a time stamp in each entry, needs O(n) to find the oldest entry to evict.

## Pitfalls

- **Forgetting that a get is a use.** A cache that only reorders on put evicts keys that
  are being read all the time.
- **Updating one structure and not the other.** Every key must be in both. Evicting has to
  remove the table entry as well as the node, or the table keeps a reference to a node that
  is gone.
- **The ends of the list.** Moving the head is no move at all. Moving or evicting the tail
  changes `tail`. With a capacity of 1, evicting empties the list, and both `head` and
  `tail` must be cleared.
- **Assuming it always helps.** In **Three keys taking turns in a cache of two**, each key
  is evicted just before it is asked for again, and every get misses. LRU is only as good
  as its bet.
- **Sharing it between threads.** Even a get rewrites the list, so readers need the same
  protection as writers.

## In practice

Python offers `functools.lru_cache` to cache a function's results, and
`collections.OrderedDict`, whose `move_to_end` and `popitem` make an LRU cache in a few
lines. Java's `LinkedHashMap` can keep its entries in access order and calls
`removeEldestEntry` after each insertion, which is all an LRU cache needs. C++ and C# have
no ready-made one; the usual construction pairs `std::list` with `std::unordered_map`, or
`LinkedList<T>` with `Dictionary`, storing in the map a reference to the list node.

Exact LRU costs a few writes on every read. Systems that cannot afford that, such as an
operating system choosing which page of memory to evict, use cheaper approximations of it,
for example the clock algorithm.
