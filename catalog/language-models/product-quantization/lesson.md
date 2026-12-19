## The idea

A vector search engine may hold millions of embeddings of hundreds of numbers each. Storing
them all at full precision is expensive, and comparing a query with each of them reads all
that memory. **Product quantization** (PQ) compresses every vector to a few small codes and
still lets a query be compared with each one quickly.

1. **Cut every vector into M parts** of equal width: a vector of 8 numbers becomes 2 parts
   of 4, or 4 parts of 2.
2. **Learn a codebook per part.** Run k-means on that part of all the vectors, giving k
   centroids (here k is 2 or 4; in practice 256, one byte).
3. **Encode.** Replace each part of each vector by the number of its nearest centroid. A
   vector is now M small codes.
4. **Search with lookup tables.** For a query, compute once the squared distance from each
   of its parts to each centroid of that part: an M × k table. The approximate distance to
   any stored vector is then the sum of M table entries, one per code. No stored vector is
   ever decompressed.

What is real and what is a stand-in: the vectors are random points (around a few cluster
centres, or uniform in a box) drawn from a seeded generator, not embeddings of any text.
The k-means training, the encoding, the lookup tables and the comparison with exact search
are the real algorithm, at a size that fits on screen.

On screen the plane *part 1* shows the first two coordinates of every vector (its first
part, when parts have two numbers), coloured by the centroid it belongs to, the centroids
as diamonds and the query as a marked diamond; the iteration counter and the number of
codes that changed follow k-means as it runs. The table *codes* lists each vector's codes,
its approximate distance and its exact one. *query to centroids* is the lookup table.
*nearest* sets the exact top 5 beside the PQ top 5; a PQ answer that is also among the true
top 5 is marked as such.

## Why it works

Squared distance splits over parts: the squared distance between two vectors is the sum
of the squared distances between their parts. Replacing a stored vector's part by its
centroid changes that part's distance only a little when the centroid is near the part.
So the sum of table entries approximates the true distance, and its error is the error of
the codebooks. Because the codebooks are learned from the data, they put centroids where
the vectors actually are.

**Clustered vectors: part centroids fit the data and the approximate nearest match the
true ones** has 16 vectors of 4 numbers around 4 centres, 2 parts with 4 centroids each.
k-means settles after one update (its second pass changes no code), each vector is stored
as 2 codes of 2 bits, and the PQ top 5 is exactly the true top 5. Over 20 more queries it finds 4.1 of the true 5 on
average.

**Uniform vectors: no clusters to find, so codes lose more and the rankings differ** uses
vectors spread evenly over 8 numbers, still cut into 2 parts with 4 centroids. Four
centroids cannot sit close to every point of a 4-dimensional part; the PQ top 5 shares only
3 vectors with the true top 5 (3.4 on average).

**Two centroids per part: codes too coarse to tell vectors apart** goes back to the
clustered data with k = 2. Many vectors now get identical codes and identical approximate
distances, and only 2 of the true top 5 are found for this query (3.25 on average).

**Four parts of two coordinates: finer codes recover more of the true nearest** keeps the
uniform 8-number data but uses 4 parts. Each part is smaller, so 4 centroids cover it
better, and the codes say more: 4 of the true 5 here, 3.95 on average, at the price of 4
codes per vector instead of 2.

## Cost

| Measure | Exact search | Product quantization |
|---|---|---|
| Memory per vector | d numbers (8 bytes each here) | M codes of log₂ k bits |
| Per query, setup | none | M · k part distances of d / M numbers: O(k · d) |
| Per stored vector | d multiply-adds | M table lookups and adds |
| Training | none | k-means on each part |

With d = 768 floats (3 KB) and M = 96 one-byte codes, a vector shrinks to 96 bytes, and a
scan reads 32 times less memory. The approximation means the PQ ranking must usually be
checked: the top few hundred by PQ distance are re-ranked by exact distance.

## Pitfalls

- **More parts or more centroids, better recall, more bytes.** M and k trade memory for
  accuracy, and there is no free setting.
- **Parts must be comparable.** If some coordinates vary far more than others, the parts
  that hold them dominate. Vectors are often rotated or normalised before PQ so that each
  part carries a similar share.
- **Ties.** With few centroids many vectors share all their codes, and their order among
  themselves is arbitrary (here: by number).
- **The codebooks age.** If new vectors come from a different distribution, the old
  centroids fit them poorly; the codebooks must be retrained.
- **A toy scale.** With 16 vectors an exact scan is trivially cheap; the numbers here show
  the behaviour, not the speed.

## In practice

Product quantization is one of the standard compression schemes in vector search
libraries and databases. It is usually combined with a coarse index: an inverted file
(the vectors are first grouped by a k-means of whole vectors, and a query visits only the
nearest groups) or a graph index such as HNSW (see that topic), with PQ codes stored in the
lists or nodes and the best candidates re-ranked exactly. The same split-and-quantize idea
appears in weight quantization of models (see that topic), and k-means itself has its own
topic. Embedding similarity search shows the exact search that PQ approximates.
