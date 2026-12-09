## The idea

Breadth-first search from a source finds a target by flooding outwards, layer by layer,
until the flood reaches it. Most of what it floods lies in directions that have nothing to
do with the target.

When the target is known, flood from **both ends**. One search starts at the source, the
other at the target, and they take turns to advance by one whole layer. As soon as one of
them looks along an edge and sees a node the other has already reached, the two half-paths
are joined into the answer.

On screen the two searches have their own colours and their own queues:

- nodes finished by the **forward** search, from the source, turn blue;
- nodes finished by the **backward** search, from the target, turn green;
- yellow nodes are waiting in one of the two queues, shown under the picture.

The number beside a node is its distance from the end whose search reached it. When the
searches meet across an edge, the path length is the two numbers at its ends plus one for
the edge itself: the note spells out the sum, and the path turns orange.

## Why it works

Each search on its own is ordinary breadth-first search, so its numbers are true shortest
distances from its own end.

Suppose the forward search has finished every node within distance `a` of the source, the
backward search every node within `b` of the target, and they have not met. Then no path
from source to target has `a + b` edges or fewer: such a path would contain a node within
`a` of the source and within `b` of the target, which both searches would have reached, and
the second to arrive would have noticed the first.

Now a search advancing its next layer finds an edge from one of its nodes to a node of the
other. That gives a path of at most `a + 1 + b` edges, and nothing shorter exists, so it is
a shortest path. This argument needs whole layers. A search that stopped in the middle of a
layer and handed over could let the other side meet it along a path that is one edge too
long.

If either queue empties first, that search has seen everything it can ever reach and the
other end is not there, so there is no path. In **No path: the target is on an island** the
backward search runs out after three nodes and the answer is known at once. A search from
the source alone would have had to visit all eleven nodes on the mainland to be sure.

## Cost

In the worst case both searches cover the whole graph: `O(V + E)`, the same as one
breadth-first search, and twice the bookkeeping.

The gain comes from how fast layers grow. If each node has about `b` neighbours and the ends
are `d` edges apart, one search reaches about `b^d` nodes. Two searches of depth `d/2` reach
about `2·b^(d/2)`: with `b = 10` and `d = 6` that is two thousand nodes in place of a
million.

The inputs are too small for numbers like that, but the pattern shows. In **Two districts
joined by one road** the searches process 6 nodes between them, where a search from S alone
processes 10: it has to work through all of S's side streets before it gets far enough down
the road. In **Street grid, corner to corner** it is 7 against 14. A grid's layers grow only
linearly, so two half-size floods cover about half the area of one large one, and the saving
never gets better than about a factor of two. On a single long path there is no saving at
all.

## Pitfalls

- **Stopping at the first touch in the wrong way.** Alternate whole layers, and check for
  the other search when an edge is examined, as here. Alternating node by node and stopping
  at the first touch can return a path that is one edge too long.
- **Directed graphs.** The backward search has to follow edges against their direction, so
  it needs the incoming edges of every node. This version assumes an undirected graph.
- **The target must be known.** "Find the nearest node with some property" has no single
  place to start the backward search from.
- **Weighted edges.** The two-ended version of Dijkstra's algorithm exists, but its stopping
  rule is subtler: the first node settled by both sides is not necessarily on a shortest
  path.
- **Joining the halves.** One half-path is found by walking parents back to the source and
  must be reversed; the other already runs towards the target.

## In practice

Two-ended search is how "how many handshakes apart are these two people?" is answered on a
social network with a billion members, where a one-ended search would touch most of the
graph within a few layers. Route planners use bidirectional Dijkstra and A*, and
preprocessing methods such as contraction hierarchies are built around a search from each
end. Puzzle solvers use it when the solved position is known: meeting in the middle halves
the depth that has to be explored, which is the difference between feasible and not.
