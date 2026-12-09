## The idea

Dijkstra's algorithm settles nodes in order of distance, and a binary heap is the usual way
to find the next one. When every edge weight is a small whole number, there is a simpler
structure: an array of **buckets**, one per distance. Put each discovered node in the bucket
for its tentative distance, then empty the buckets in order: everything in bucket 0, then
bucket 1, and so on. Taking a node out of the bucket for the current distance settles it,
exactly as popping the heap would.

The array does not have to be long. If the largest weight is C, every node waiting at any
moment has a tentative distance between the current distance `d` and `d + C`: it was
reached from a settled node, at distance at most `d`, by one edge of weight at most C. So
C + 1 buckets used in a ring are enough. A node at distance x waits in bucket `x mod (C + 1)`,
and no bucket ever holds two different distances at once. The note at the start gives the
count; `distance` is the scan as it moves round the ring.

In **Weights 1 to 4: five buckets**, A is first put in bucket 4 at distance 4. When B is
settled at distance 1 it offers A a route of 1 + 2 = 3, and A moves from bucket 4 to bucket 3:
the old entry is taken out, the new one put in. D, at distance 5, waits in bucket 0 while
the scan is still at 1; the ring has wrapped.

## Why it works

It is Dijkstra's algorithm with a different priority queue, so the correctness argument is
Dijkstra's: when the scan reaches distance `d`, every node with a smaller true distance is
already settled, and a node taken from bucket `d` has no cheaper route left, because any
other route leaves the settled region through a node at distance at least `d` and adds
non-negative weights. The ring only needs the fact above, that waiting distances span at
most C + 1 consecutive values, so the bucket `x mod (C + 1)` cannot be confused with
`x + C + 1`.

**Every weight 1: two buckets, as in breadth-first search** is the smallest case. With C = 1
there are two buckets, and the nodes alternate between them layer by layer: this is
breadth-first search with its queue split into "this layer" and "next layer". Edges of
weight 0 also work: the node goes into the bucket being emptied and is settled in the same
round.

## Cost

Every edge is relaxed once, and each relaxation is `O(1)`: a bucket insertion, and perhaps a
removal from another bucket. The scan advances the distance one step at a time up to the
largest distance, which is at most `C · (V − 1)`. So the total is **O(E + V · C)**. For
small C that beats the `O((V + E) log V)` of a binary heap.

**Heavy edges: many empty buckets to pass** shows the other side. With weights of 6 the
scan makes fifteen probes to reach D at distance 14, and ten of them find an empty
bucket. When C is large compared with the number of nodes, the scanning dominates and a heap
is better.

Space is `O(V + C)`: the distances and C + 1 buckets.

## Pitfalls

- **Weights that are not whole numbers, or are negative.** Buckets need integer distances,
  and the bound on the waiting span needs non-negative weights.
- **Too few buckets.** With only C buckets, distances `d` and `d + C` would share one, and
  a node could be settled at the wrong time.
- **Leaving stale entries.** If a node's old entry is not removed when it moves to an
  earlier bucket, it is met again later and must be recognised as stale. Removing it needs
  to know where it is: a real implementation keeps each bucket as a doubly linked list and
  stores, for every node, its place in its bucket. Here the bucket is searched, which is
  fine for a picture this small.
- **Stopping the scan.** The loop ends when no node is waiting anywhere, not at the first
  empty bucket: empty buckets are normal while waiting nodes sit further round the ring.

## In practice

Dial published the idea in 1969 for road networks, whose travel times are small integers.
The same bucket queue appears wherever priorities are small integers: in the k-core
decomposition (buckets of nodes by degree), in the 0-1 BFS deque that handles weights 0 and
1, in radix heaps, which use buckets of growing width to cover larger weights, and in
schedulers with a fixed number of priority levels. Delta-stepping, a parallel shortest-path
algorithm, generalises it with buckets that each hold a range of distances.
