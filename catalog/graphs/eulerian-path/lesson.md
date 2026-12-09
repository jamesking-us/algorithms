## The idea

Can a figure be drawn without lifting the pen and without going over any line twice? In
graph terms: is there a walk that uses every edge exactly once? Such a walk is an
**Eulerian trail**, and an **Eulerian circuit** if it ends where it began. Nodes may be
passed through as often as needed. Only edges are used up.

Whether one exists can be decided by counting. Every time a walk passes through a node it
uses two of that node's edges, one to arrive and one to leave. So every node must have an
even number of edges, except the two ends of the walk, which have one edge left over each.
A connected graph therefore has

- an Eulerian circuit if no node is odd,
- an Eulerian trail if exactly two nodes are odd, running from one to the other,
- nothing if more than two are odd.

The animation starts with this count. The number beside each node is how many of its
edges are still unused, and the odd nodes turn pink. **The bridges of Königsberg: no
trail** stops right there: four pieces of land, all odd. This is the puzzle Euler settled
in 1736. The city had two pairs of bridges joining the same land, and each pair is drawn
here with a small node, p or q, in the middle of one of the two, which changes nothing
because a midpoint has two edges.

When a trail exists, **Hierholzer's algorithm** finds it. Walk from the start along any
unused edge, and keep going until the current node has none left. Each edge turns light
blue as it is walked and the counts at its two ends go down. The nodes on the way are
kept on a stack. When the walk is stuck, the node on top of the stack is finished: pop it,
add it to the trail, and try again from the node now on top. That node may still have
unused edges, in which case a new walk sets off from it, and it will come back, because
every node on a detour has an even number of unused edges. Edges turn orange as the trail
claims them.

In **Three triangles: a circuit** the first walk goes A, B, C and back to A, where it is
stuck with six edges untouched. Backing up, C still has two: the walk goes round the
right-hand triangle and returns. Then B does the same on the left. In **The house: a trail
between two odd nodes** the walk starts at A and gets stuck at B, the other odd node,
after only four edges. The rest are picked up from D on the way back.

## Why it works

Getting stuck can only happen in the right place. A walk that enters a node other than
its start has used an odd number of that node's edges, counting the one it arrived on. If
the node has an even number in total, one is left to leave by. So with no odd nodes the
walk can stop only at its start, and with two it starts at one and can stop only at the
other.

The first walk may miss edges. But the stack holds exactly the nodes of the walk so far,
and popping retraces it backwards. Whenever a node with unused edges comes to the top, a
new walk leaves from it. By then every node has an even number of unused edges: the first
walk took an odd number only from the two odd nodes, if there were any, and a closed walk
takes an even number from every node. So the new walk can only stop back at the node it
left from: it is a closed detour. On the stack
it sits above that node, and is popped and written into the trail before the node itself
is. That is the splice: the detour is inserted into the trail at the point where it
touches.

Every edge is pushed once and popped once. If the graph is connected, every edge is
reachable from some node on the stack, so none is missed.

The trail comes out in the order of popping, which is the reverse of the order of
walking. In an undirected graph a trail read backwards is still a trail, so the list on
screen can be read left to right as it stands.

## Cost

Counting edges at each node is O(V + E). In the walk each edge is walked once and each
node is pushed and popped once per edge that reaches it, so the work is O(E), provided
that finding "an unused edge here" does not rescan edges already used. The code keeps a
position in each node's list of edges that only moves forward. Without it, a node with
many edges is rescanned from the beginning on every visit, and the total becomes O(E²) in
the worst case.

Space is O(V + E) for the lists of edges, the used flags, the stack and the trail.

## Pitfalls

- **Checking the counts but not the connection.** Two separate triangles have no odd
  node and no Eulerian circuit. The edges must all lie in one piece. Nodes with no edges
  at all do not matter. Here the walk itself reveals the problem: it ends with edges it
  never reached.
- **Starting in the wrong place.** With two odd nodes the walk must start at one of them.
  With none, any node that has an edge will do.
- **Marking nodes as visited.** This is not a search. Nodes are revisited freely, and it
  is edges that are used up. In an undirected graph the edge must be marked once for both
  of its ends, which is why the code keeps one flag per edge and not one per direction.
- **Joining walks greedily.** Walking until stuck and declaring the result the answer is
  wrong whenever the first walk closes early, as in both of the first two inputs. The
  stack is what puts the detours in the right place.
- **Recursion.** The same algorithm is often written recursively. Its depth is the
  number of edges, which overflows the call stack on large graphs.
- **Directed graphs.** The condition changes: at every node as many edges must arrive as
  leave, except that the start may have one more leaving and the end one more arriving.
  The popped order must then be reversed.

## In practice

The best-known use is genome assembly. Short reads of DNA are broken into overlapping
pieces of length k, each piece becomes an edge of a de Bruijn graph, and a walk that uses
every edge spells out a sequence that contains every piece. The same graph gives de
Bruijn sequences: the shortest string containing every code of a given length.

Route planning for work that must cover every street, such as snow ploughing, refuse
collection, postal delivery and street mapping, starts from the same idea. Real street
networks usually have many odd junctions, so the task becomes choosing which streets to
travel twice as cheaply as possible, and then following an Eulerian circuit of the result.
This is the Chinese postman problem.

The contrast with Hamiltonian paths is worth knowing. Using every *edge* once is decided
by counting and solved in linear time. Visiting every *node* once is NP-complete.
