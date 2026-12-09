## The idea

In a directed graph two nodes are **strongly connected** when each can reach the other. The
strongly connected components are the largest groups in which that holds for every pair.

This is **Kosaraju's algorithm**: two depth-first passes. (Tarjan's algorithm needs only one
pass but keeps two numbers for every node; Kosaraju's is easier to watch.)

**Pass 1** is an ordinary depth-first search of the whole graph. Each node is pushed on the
`finished` stack at the moment its call returns and it turns blue, so the last node to finish
ends up on top.

**Pass 2** pops the stack. A popped node without a number starts a new component, and from it
the search follows edges **backwards**, giving the same number to every unnumbered node it
reaches (green). Edges used this way turn blue. An edge that arrives from an earlier
component is greyed out: it runs between two components. Popped nodes that already have a
number are skipped.

## Why it works

Pass 1 guarantees this: if an edge leads from component X to a different component Y, the
last node of X to finish does so after every node of Y. Either the search enters X first, and
then it explores all of Y through that edge before backing out of X; or it enters Y first,
and since Y cannot reach X, it finishes all of Y before it ever enters X.

So the top unnumbered node on the stack lies in a component that receives no edges from any
other unnumbered component. Walking backwards from it reaches its whole component, because
every node there can reach it, and beyond that only components that are already numbered,
where the walk stops. Each walk therefore collects exactly one component.

As a bonus the components come out in dependency order: every grey edge leads from a lower
number to a higher one.

## Cost

Two depth-first searches plus one pass over the edges to build the backward lists:
`O(V + E)` time. The backward lists are a second copy of the graph: `O(V + E)` space.

## Pitfalls

- **Following edges forwards in pass 2.** In the **Three groups** input a forward search from
  F, the first node popped, would sweep up all eight nodes.
- **Taking the nodes in the wrong order.** Pass 2 must go by the stack, latest finish first.
  In node order or discovery order the backward walk can run on into a neighbouring group.
- **Leaving nodes out of pass 1.** In **Three groups** the search from A never reaches F, G
  or H; a second search has to start at F.
- **Mistaking it for ordinary connectivity.** The **No cycles** input is in one piece if you
  ignore the arrows, yet it has six components: no two nodes can reach each other.

## In practice

A component need not be a single loop: in **Two loops sharing a node** two loops meet at A,
and all seven nodes are one component. Shrink every component to a point and what remains
has no cycles and can be topologically sorted. Compilers use that to find groups of functions
that call each other, package managers to find circular dependencies, and 2-SAT solvers to
decide whether a formula can be satisfied. Most libraries implement Tarjan's algorithm, which
avoids building the backward lists.
