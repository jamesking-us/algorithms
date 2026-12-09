## The idea

A **clique** is a set of nodes that are all joined to each other. It is **maximal** when
no other node could join it: every outside node misses at least one member. Bron and
Kerbosch's algorithm lists every maximal clique of a graph exactly once.

Each recursive call, `expand` on the call stack, carries three sets:

- **R**, the clique being built (orange, "In R"),
- **P**, the candidates: nodes joined to every member of R that could still be added
  (yellow, "In P"),
- **X**, the excluded: nodes that are also joined to every member of R, but whose cliques
  with R have all been reported already (grey, "In X").

If P and X are both empty, R cannot grow and nothing was skipped, so R is a maximal clique:
it turns green and is added to `cliques`. Otherwise the call picks a node v from P and
recurses with R plus v, keeping in P and X only the neighbours of v. When that call returns,
v moves from P to X: every clique containing R and v has been listed.

**Pivoting** cuts the work. Choose a pivot u (pink) from P or X with as many neighbours in P
as possible. Any maximal clique containing R must contain u or some node that is *not* a
neighbour of u: otherwise u could be added to it. So the call only needs to branch on the
nodes of P outside u's neighbourhood. In **Six nodes, five maximal cliques** the first pivot
is B, with neighbours A, C and E, so the top call branches only on B, D and F.

## Why it works

Every maximal clique Q is found: follow the branches that add the members of Q one by one.
Each such node is in P when its turn comes, because it is joined to everything in R, and the
pivot rule never skips all of them, since Q contains the pivot or a non-neighbour of it.
When R = Q, the candidates and excluded nodes must be empty, or Q would not be maximal.

No clique is reported twice, and nothing that is not maximal is reported. After the branch
on v returns, v sits in X, and X is passed down: any later call whose R could be extended by
v has v in X, so it does not report. The last call of **Six nodes, five maximal cliques**
shows this: R = {F} with D in X. {F} is not maximal, because D could join it, and {D, F} was
already listed, so the call ends silently. **Cliques that share nodes** has such a dead end
too, R = {C, D, F} with E in X.

## Cost

A graph on V nodes can have up to 3^(V/3) maximal cliques (Moon and Moser), so no algorithm
that lists them all can be faster than that in the worst case. With the pivot chosen to have
the most neighbours in P, as here, Tomita, Tanaka and Takahashi proved the running time is
**O(3^(V/3))**, which is optimal. Each call spends `O(V²)` choosing the pivot and building the
smaller sets with an adjacency matrix.

The pivot matters a great deal. **A five-node clique: the pivot cuts the branches** makes
only seven calls: the first pivot A is joined to every other node, so the top call branches
on A alone, and each level below adds one node of the clique. Without a pivot the search
would branch on every candidate at every level, about 2^5 calls for the clique alone.

The recursion is at most V deep, and each level holds its own R, P and X: `O(V²)` space.

## Pitfalls

- **Forgetting X.** Without it, the algorithm reports non-maximal cliques, or the same
  clique many times.
- **Branching on a changing set.** The nodes to branch on are fixed when the call starts;
  P shrinks as the loop runs, and iterating over P itself while removing from it skips
  nodes.
- **Choosing the pivot only from P.** The pivot may come from X too, and a pivot from X is
  often the one that prunes most.
- **Expecting maximum from maximal.** Listing maximal cliques is not the same as finding
  the largest clique, which is NP-hard; the largest clique is simply the biggest one on the
  list.

## In practice

Maximal cliques show up as groups of mutual friends in social networks, protein complexes
in interaction networks, and sets of compatible observations in computer vision and
bioinformatics. Bron-Kerbosch with pivoting is what NetworkX's `find_cliques` implements.
On large sparse graphs it is usually run once per node in a degeneracy order (the order of
the k-core decomposition), with P limited to the later neighbours, which keeps each P
small.
