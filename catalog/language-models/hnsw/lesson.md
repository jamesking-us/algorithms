## The idea

A **vector database** stores embeddings and answers one question: which stored vectors are
nearest to this query vector? Measuring the distance to every vector is exact and too slow
for millions of them. **HNSW**, a hierarchical navigable small world graph, is the index most
often put in front: a graph in which every point is linked to a few of its near neighbours,
so that a search can walk towards the query instead of scanning. **Codebase indexing** is one
use: the chunks of a repository are embedded in advance and stored in such an index, so that
code related to a question can be fetched quickly.

The graph has layers. Layer 0 holds every point. Each point is also given a top layer at
random: it goes one layer higher with probability 1/M, and then again with the same
probability. So layer 1 holds a random fraction of the points and layer 2 a fraction of
those. Within each layer a point is linked to at most M near neighbours, and 2 × M in layer 0.

- **Insert**: draw the point's top layer, then in each of its layers find its nearest
  points and link to up to M of them. A neighbour left with too many links drops its longest.
- **Search**: start at the entry point in the top layer. Move to whichever linked neighbour
  is nearer the query, until none is. Drop one layer and repeat from there. In layer 0 keep
  a **beam** of the ef best points found so far, and follow links from the beam until
  nothing reachable can improve it.

Everything on screen is the real mechanism, and no model runs. Two things are simplified.
The points are in two dimensions with straight-line distance, standing in for embeddings of
hundreds of dimensions. And the index is a teaching version: it has at most three layers,
links to the plain M nearest, and prunes by dropping the longest link, where production
versions choose neighbours more carefully. Nothing here is split into tokens.

The three planes are layers 2, 1 and 0, named on their axes. First the 16 points are
inserted one by one and their links drawn; the searches done during insertion are not shown.
Then the query q appears on every layer. A line from q to a point means its distance is
being measured, and Variables counts the distances. Points are marked "In the beam",
"Following its links" while their neighbours are examined, and "Measured and passed over".
At the end the answer is marked and compared with a brute-force scan of all 16 points.

## Why it works

The upper layers are express lanes, as in a skip list. They hold few points, so their links
are long, and a couple of hops cross the whole space. Each layer down has more points and
shorter links, and the walk continues from where the layer above left off.

**ef = 1: the greedy search finds the nearest point after 6 of 16 distances**. Layer 2 holds
only H and N. The search starts at H, finds N nearer and moves. In layer 1, N is linked to G
and P; G is nearer. In layer 0, G's neighbours E and B are both farther than G, so G is the
answer, and the brute-force scan agrees. Ten points were never looked at.

**ef = 1: the greedy search gets stuck at a point that is not the nearest**. A different
query leads through N to P. In layer 0 both of P's neighbours are farther than P, so the
walk stops. But I is much nearer the query, and no link leads from P to it. P is a **local
minimum**: better than everything it is linked to, and not the best.

**The same query with ef = 3: found, after 11 distances instead of 6**. With a beam of three,
P's neighbours E and K are kept instead of being passed over, and their links are followed
too. K leads to C, C to D, and D to I. A wider beam walks around the dead end, and pays for
it in distances.

**The same query with M = 3: more links, and the greedy search gets there**. The index is
rebuilt, with another seed, allowing 3 links per point in the upper layers and 6 in layer 0:
36 links in layer 0 instead of 22. The random draws differ, so the upper layers do too, but
the walk again arrives at P, and this time P has a link to I. The greedy search finds it
after 9 distances.

## Cost

| Measure | Cost |
|---|---|
| Brute force, one query | n distances |
| HNSW, one query | typically about log n hops, each measuring up to M neighbours (2 × M in layer 0), plus the beam's exploration; no worst-case guarantee |
| Inserting one point | one search with a beam of ef_construction in each of its layers |
| Memory | the vectors, plus up to 2 × M links per point in layer 0 and a little more for the layers above |

The logarithm is an expectation for well-spread data, not a promise. The numbers on screen
are for 16 points, where the saving is modest. The gap grows with n: the scan grows in step
with the collection and the walk hardly at all.

## Pitfalls

- **The answer is approximate.** The second input is not a bug; it is what the index trades
  for speed. The fraction of true nearest neighbours that are returned, the recall, has to
  be measured against a brute-force scan on sample queries.
- **Three settings, three costs.** ef is paid at query time. M is paid in memory and at
  every hop. ef_construction is paid once, when building, and buys better links.
- **The graph depends on insertion order and on the random draws.** The same points with
  another seed give another graph, and a query that failed may succeed, or the reverse.
- **Deleting is awkward.** Removing a point removes links that other walks depended on. Many
  implementations only mark points as deleted and rebuild from time to time.
- **Filters interact badly.** "Nearest among the documents this user may see" can strand the
  walk among points that fail the filter.
- **Two dimensions flatter the method.** In high dimensions distances are harder to tell
  apart, and more links and a wider beam are needed for the same recall.
- **Ties.** Of two equally near points, the one inserted first counts as nearer here.

## In practice

HNSW is the default index of most vector stores and nearest-neighbour libraries. M is
usually a small two-digit number and ef some tens to a few hundred, chosen by measuring
recall and latency on real queries. For very large collections it is combined with
compression of the vectors, or replaced by indexes that live on disk. For a few thousand
vectors, which covers many codebases, the brute-force scan is simpler and exact.
