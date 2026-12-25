## The idea

**Agglomerative clustering** builds a whole family of clusterings at once. It starts with
every point in a cluster of its own and repeats one step: **merge the two closest
clusters**. After n − 1 merges everything is in one cluster, and the order of the merges
forms a tree, the **dendrogram**. Cutting the tree at some height gives a clustering with as
many groups as branches cross the cut.

What "closest clusters" means is the **linkage**:

- **Single linkage**: the distance between the two closest members, one from each cluster.
- **Complete linkage**: the distance between the two farthest members.

On screen the points are lettered. First a line joins every pair while the table of
distances fills in; only the upper half is used, a distance between clusters i and j
living in the row of the smaller one. Each round the smallest entry is marked as the
**Closest pair**, a line is drawn between the two points that realise the linkage distance
(the nearest pair for single, the farthest for complete), and a new node in the dendrogram
joins the two clusters' nodes, labelled with the merge distance. Then the table shrinks: the
merged cluster's row is updated and the other cluster's row and column are emptied.

Distances here are **squared** distances. Squaring keeps their order, so every merge is the
same as with ordinary distances, but the dendrogram's labels are the squares.

## Why it works

The table never has to be recomputed from the points. The distance from a merged cluster to
any other cluster C follows from the two old distances: the smaller of the two for single
linkage, the larger for complete (the **Lance-Williams** update). Each merge therefore only
rewrites one row of the table.

Single linkage merges exactly along a **minimum spanning tree**: the merges are the tree's
edges in increasing order of length, which is Kruskal's algorithm. Complete linkage has no
such shortcut; it asks every merged cluster to be small in diameter, so it prefers compact
blobs.

The two rows of points show the difference. Points within a row are 2 apart (squared 4);
the rows are 2.5 apart with a slight offset (squared 6.5). In **Two rows, single linkage:
chains follow the rows** each row joins up link by link at distance 4, and the last two
clusters are the two rows. In **The same rows, complete linkage: compact blocks** a long row
has a large diameter, so complete linkage would rather join neighbours across the rows; the
two clusters left are a left block (A, B, F, G) and a right block of the other six.
**Three blobs, merged all the way to one** shows a full dendrogram: three tight subtrees,
then two long merges whose labels jump.

## Cost

| Measure | Cost |
|---|---|
| Distance table | O(n²) time and memory |
| Finding the closest pair | O(n²) per merge here, so O(n³) overall |
| With a priority queue per row | O(n² log n) |
| Single linkage via a spanning tree | O(n²) |

## Pitfalls

- **Memory.** The table is n². At 100 000 points that is ten billion entries; such data
  needs single linkage through a spanning tree, or a different method.
- **Chaining.** Single linkage joins two groups as soon as any one pair of points is close,
  so a thin trail of points can merge clusters that look separate.
- **Outliers under complete linkage.** One far point makes its cluster's diameter large and
  keeps it from merging, or drags a merge into a strange shape.
- **Ties.** When two pairs are equally close, the merge order (and sometimes the final
  clusters) depends on the tie rule. Here the first pair in reading order of the table wins.
- **Where to cut.** The dendrogram does not choose the number of clusters. A long vertical
  gap between merge heights is the usual hint.

## In practice

Hierarchical clustering is used when the nested structure itself is wanted: gene expression
heat maps with dendrograms along the edges, phylogenetic trees (UPGMA is average linkage),
document and customer taxonomies. **Ward's linkage**, which merges the pair that raises the
total within-cluster variance least, is the default in scikit-learn and a common choice in
scipy (whose own default is single linkage), because it tends to give even, compact clusters.