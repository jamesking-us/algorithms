## The idea

Run a depth-first search over a directed graph and give every node one of three states.
**Unseen** nodes have no colour. A node is **on the current path** (orange) from the moment
its call starts until it returns: these are exactly the nodes on the call stack. A node is
**finished** (blue) once its call has returned.

Each edge the search examines falls into one of three cases. If it leads to an unseen node,
go deeper. If it leads to an orange node, that is a cycle: the path already runs from that
node down to this one, and the edge closes the loop. The loop is drawn in red and listed in
`cycle`. If it leads to a finished node, nothing happens, and the edge is greyed out.

## Why it works

The orange nodes always form one path, in the order of the call stack, each joined to the
next by an edge. So an edge from the newest orange node back to any orange node really does
close a cycle. There are no false alarms.

Nor can a cycle be missed. Take any cycle and the first of its nodes that the search enters.
The rest of the cycle is still unseen, so before that first call returns the search works its
way round to the node just before it on the cycle, and examines the edge that leads back.
The first node is still orange at that moment. (The search may of course stop earlier, at a
different cycle.)

## Cost

This is depth-first search with a little extra state: `O(V + E)` time, `O(V)` space. It stops
at the first cycle, so with luck it looks at only a small part of the graph.

## Pitfalls

- **Two states are not enough.** Pick the **No cycle: two routes to the same node** input.
  Four times the search meets a node it has visited before (the grey edges), and none of
  them is a cycle, because the node is finished, not on the current path. A test for
  "visited before" would report a cycle that is not there.
- **Start from every node.** In **A cycle the first search cannot reach** the search from A
  finishes without finding anything. The cycle E → F → G turns up only when a second search
  starts at D.
- **Undirected graphs.** There every edge leads straight back to the node you came from. The
  rule becomes: ignore the edge to your parent, and any other visited neighbour is a cycle.
- **Deep recursion.** As with any recursive depth-first search, a long path can overflow the
  call stack.

## In practice

A build tool refusing circular dependencies, a spreadsheet reporting a circular reference
and a database detecting deadlock among transactions that wait for each other are all
running this search. Handing back the cycle itself, not just "yes", is what makes the error
message useful. A graph that passes the test is acyclic and can be topologically sorted.
