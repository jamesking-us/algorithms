## The idea

A balanced search tree finds the successor of a key in `O(log n)` comparisons, and for keys
that are only compared with each other that is the best possible. A van Emde Boas tree does
better by using the keys as numbers. It stores a set of integers in `0..u-1`, and insert and
successor take `O(log log u)`: for 32-bit keys, about five steps.

A structure over a universe of size `u` splits each value `x` into a cluster number
`high(x) = x / √u` and a position inside the cluster `low(x) = x mod √u`. It holds:

- its **minimum** and **maximum**, shown in its box (one number when they are equal, none when
  it is empty);
- **clusters**, each a van Emde Boas structure over `√u` values, holding the `low` parts of the
  values with that `high` part; the edges to them are labelled `c0`, `c1`, ...;
- a **summary**, a structure over `√u` values holding the numbers of the clusters in use, on
  the edge labelled `summary`.

Each box is labelled with its universe, `u=16` at the `root`, then `u=4`, then `u=2`. Clusters
and summaries are created the first time something goes into them, so the picture only shows
the parts in use. The structures an operation visits are marked.

One rule makes it fast: **the minimum is stored only in the box**, never in a cluster. All the
other values are in their clusters as well.

## Why it works

The running time follows from the recurrence `T(u) = T(√u) + O(1)`: each operation makes
**one** recursive call on a universe of size `√u`. Writing `u = 2^(2^k)`, each call halves the
exponent's exponent, so there are `log log u` calls.

**Insert** must not make two recursive calls, one into the cluster and one into the summary.
The stored minimum avoids it. If the cluster that `x` belongs to is empty, `x` becomes its
minimum without any recursion (the cluster's box is just written), and the one real recursive
call goes to the summary, to record the cluster as in use. If the cluster is not empty, the
summary already knows it, and the one recursive call goes into the cluster. **Insert 2, 3, 4,
5, 7, 14 and 15 into a universe of 16** shows both cases; the note says "The cluster is empty:
record ... in the summary" for the first.

If `x` is smaller than the minimum, the two swap: `x` becomes the minimum and the old minimum
is inserted instead. **Falling values: each new minimum pushes the old one down** inserts 13,
9, 6 and 1, and every insert does that swap at the root and sometimes again lower down.

**Successor** again makes one recursive call. If `x` is below the minimum, the minimum is the
answer. Otherwise read the maximum of `x`'s own cluster: if `low(x)` is below it, the answer is
inside that cluster. If not, ask the summary for the next cluster in use, and its minimum, read
from its box without recursion, is the answer. **Successors: inside a cluster, through the
summary, below the minimum, and none** shows all four outcomes.

## Cost

| Operation | Time |
|---|---|
| minimum, maximum | O(1) |
| insert, successor, predecessor, delete | O(log log u) |
| Memory, all clusters created up front | O(u) |
| Memory, clusters in a hash table | O(n) |

The bound depends on the universe, not on the number of values. For a universe of 2³² it is
five levels below the root, whether the set holds ten values or a billion.

This implementation creates a cluster or a summary only when something first goes into it, as
the picture shows, which saves most of the `O(u)` for sparse sets; each structure still has a
table of `√u` cluster slots.

## Pitfalls

- **Two recursive calls.** Recursing into both the cluster and the summary on every insert
  makes the time `O(log u)`, no better than a balanced tree. The minimum-kept-apart rule is
  what prevents it.
- **Forgetting that the minimum is not in a cluster.** Successor must check the stored minimum
  first, and delete of the minimum must pull the next value up out of its cluster.
- **Universe sizes.** The clean split needs `u = 2^(2^k)`: 2, 4, 16, 256, 65536. Other sizes
  need an upper and a lower square root, `2^⌈k/2⌉` and `2^⌊k/2⌋`.
- **Memory.** Allocating every cluster at once costs `O(u)` memory, which is 4 GB of pointers
  for 32-bit keys before anything is inserted.
- **The base case.** A structure over `{0, 1}` has no clusters: its minimum and maximum are the
  whole set.

## In practice

Van Emde Boas trees were introduced by Peter van Emde Boas in 1975. They are rarely used as is:
the constant factors and the memory are high, and for `n` much smaller than `u` a good B-tree
or a hash table plus sorting is usually faster. Their ideas live on in practical structures for
integer keys. **Y-fast tries** reach `O(log log u)` with `O(n)` memory by combining hash tables
with small balanced trees. Bitmap hierarchies with 64-bit words, which are a van Emde Boas tree
with `√u` replaced by 64 and a "find next set bit" instruction for the summary, are used in
schedulers, memory allocators and priority queues over small integer ranges, such as the Linux
kernel's priority bitmaps.
