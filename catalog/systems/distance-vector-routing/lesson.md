## The idea

In **distance-vector routing** no router has a map of the network. Each router knows only the cost
of its own links and keeps, for every destination, its best known distance and the neighbour to
send through, its **next hop**. Routers work in rounds:

1. A router whose distances changed sends its whole **distance vector** to every neighbour.
2. A router that hears something recomputes each destination d as the cheapest
   `cost(link to v) + v's distance to d` over its neighbours v, and remembers which v gave it.

This is the Bellman-Ford relaxation, run in parallel by the routers themselves with nobody in
charge. Distances that reach the cap, **infinity** (16 here, as in RIP), mean unreachable.

The **distances** table has one row per router: row B is B's whole vector, and so it is also what B
sends. Cells that changed in the last round are marked **Changed**, and unreachable ones are marked
**Unreachable** (the table shows the cap, 16, for infinity). The **network** graph follows one
destination, marked **Destination**. Each router's value is its distance to it, and **Route** edges
are the links routers use towards it. A link that two routers use in both directions, each
pointing at the other, is a **Routing loop**. Flashes on edges are vectors being sent, and `round`
counts the rounds.

## Why it works

With fixed positive link costs, after k rounds every router knows the cheapest route that uses at
most k links, just like Bellman-Ford after k passes. The routes stop changing after at most as many
rounds as the longest shortest path has links, and the tables then hold true shortest distances.

- **Five routers learn the network from nothing**: E's neighbours learn their direct costs in
  round 1. A first hears of E in round 2 at cost 15 (via C, 7 + 8), then 10 in round 3 and 7 in
  round 4, each time from a neighbour that had itself just found a better route. After round 5 the
  tables are stable. Then the link C-E drops from 8 to 1: C switches to it at once, D and B follow one round
  later, and A one round after that. **Good news travels fast**, one link per round.

Bad news is another matter. When a link fails, a router's neighbours still advertise routes that
went through that very link, and it cannot tell:

- **A link fails**: on the line A-B-C, the link A-B goes down in round 4. B has lost its route to A
  but C still advertises "A at 2", so B concludes it can reach A at 3 via C, which is the route
  through B itself. The B-C edge turns into a routing loop, and the two routers take turns raising
  their distance by one each round: 4, 5, 6, ... Only when they reach the cap of 16, in rounds 17
  and 18, do they agree that A is unreachable. This is **counting to infinity**; without the cap it
  would never end, and in the meantime packets for A bounce between B and C.
- **The same failure with poisoned reverse**: C reaches A through B, so in the vector it sends to
  B it reports A as unreachable (16), a "poisoned" route. B therefore never believes C can reach A.
  When the link fails, B marks A unreachable at once in round 4, C follows in round 5, and the
  tables converge in round 6.
- **A link gets dearer**: in the triangle A-B (1), B-C (1), A-C (8), the link A-B rises to 12. B and
  C again lean on each other's stale routes and count up 3, 4, 5, ... in steps of one link, until in
  round 11 C finds the direct link A-C of cost 8 cheaper than going through B, and B settles at 9
  via C. The counting stops at the cost of the detour rather than at infinity, but it takes just
  as many rounds per unit of cost. Poisoned reverse would avoid it here too: B would ignore C's
  route, take the direct link at 12, and improve to 9 once C had switched to the link A-C.

## Cost

Each round, a router that changed sends n distances to each neighbour, and every router that hears
something does O(n · degree) work to recompute. Convergence after a change that shortens routes
takes O(diameter) rounds; after a failure it can take up to about infinity / (smallest link cost)
rounds, which is why infinity must be small. RIP uses 16, which limits networks to 15 hops.

## Pitfalls

- **Counting to infinity.** Bad news spreads slowly because routers trust stale routes. Split
  horizon (never advertise a route back to the neighbour it came from) and poisoned reverse
  (advertise it back as infinity) stop the two-router loops shown here, but not loops through three
  or more routers.
- **Choosing infinity.** Too large and counting takes forever; too small and real long routes look
  unreachable.
- **Ties.** When two neighbours give the same distance, a router must keep a consistent choice
  (here, the first such neighbour in its list) or routes will flap.
- **Infinite arithmetic.** cost + 16 must still mean unreachable, so sums are capped at infinity.
- **Negative costs.** The distributed version cannot detect negative cycles the way Bellman-Ford
  can; link costs must be positive.

## In practice

RIP, from the early ARPANET and BSD's `routed`, is the classic distance-vector protocol: vectors
every 30 seconds, a hop count with 16 as infinity, split horizon with poisoned reverse, and
triggered updates when something changes. Cisco's EIGRP replaced the count with the DUAL algorithm,
which never accepts a route that could form a loop. Most large networks moved to link-state
protocols (OSPF, IS-IS), where every router floods its links and computes the routes itself with
Dijkstra's algorithm. BGP, which routes between the networks of the Internet, is a **path-vector**
protocol: it advertises the whole path, so a router can see itself in a route and reject the loop.
