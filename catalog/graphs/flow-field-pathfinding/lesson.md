## The idea

When one unit needs a path, a search such as **A\*** from the unit to its goal is the natural
choice. When a crowd of units all head for the same goal, a separate search for each one repeats
almost the same work again and again. A **flow field** searches once, backwards from the goal.

1. A **breadth-first search** outwards from the goal gives every open cell its distance to the
   goal, in steps.
2. Each cell then points to a neighbour one step nearer, the first in the order up, right, down,
   left. These arrows are the flow field.
3. Every agent, wherever it stands, follows the arrow under it. No agent searches at all.

A path along cell centres turns only at right angles and zigzags across open ground. The
**funnel algorithm** pulls it tight, like a string, into the shortest line that stays inside the
cells the path passes through. Between each pair of neighbouring cells on the path lies a
**portal**, the edge they share. The funnel keeps an apex and two sides, one through the left
ends of the portals and one through the right ends. Each new portal narrows the funnel. When one
side would cross over the other, the end of the other side is a corner of the taut path, and it
becomes the new apex.

The grid **cost** shows the distances as the search fills them in, then the arrows. In the plane
**crowd**, the walls are shaded, the goal is a diamond, and the agents are dots that step along
the arrows together, one tick at a time. The colours show the distance field. The chart **cells
searched** adds up the cells an A* search from each agent would expand, against the flat line of
the one flow field search. At the end, the first agent's walk along cell centres is drawn, and
the funnel, shown as it narrows, pulls it into the taut path.

## Why it works

Breadth-first search visits cells in order of distance, so each distance is the least number of
steps to the goal. A cell at distance d > 0 always has a neighbour at d − 1, the one it was
reached from. Following arrows lowers the distance by one at every step, so an agent reaches the
goal in exactly d steps, along a shortest path, from wherever it starts.

The funnel works because the shortest path through a corridor of convex cells is taut: it bends
only at corners of the corridor's walls, which are portal ends. As long as the next portal lies
inside the funnel, a straight line from the apex can still reach it, and no corner is needed.
When a side would cross the other, the line must bend around the end of the crossed side.

## Cost

The flow field costs one search over all reachable cells, O(cells), however many agents use it.
Each agent then pays O(1) per step to read its arrow. A* costs a search per agent, often much
less than the whole grid each, but it grows with the number of agents. The funnel is linear in the
number of portals in practice; this simple version can step back to the apex and recheck
portals, which is quadratic in the worst case.

**Six agents behind a wall: one search serves them all.** The goal is behind a wall with one
opening at the top. A* from each of the six agents expands 152 cells in all, more than twice the
64 the flow field search visits once. Agent A walks 12 steps along cell centres; the funnel
turns that into a straight run to the opening and one corner, 11.1 long.

**One agent: a single A* search is cheaper.** With only one agent, A* expands just 34 cells,
because its estimate points it straight at the goal, while the flow field still covers all 64.
The flow field pays off only when enough agents share it.

**A winding corridor: the funnel finds the corners.** The path snakes through a maze for 32 steps.
The funnel cuts the zigzags and keeps 8 corners, all at the ends of walls, for a taut length of
24.0.

## Pitfalls

- **One goal per field.** A flow field is built for one goal. Many goals need many fields, or a
  field that is recomputed when the goal moves.
- **Ties in the arrows.** Several neighbours can be one step nearer. Always taking the first in a
  fixed order makes agents hug the same lines. Real systems blend the directions or use a
  smoother distance, such as one that allows diagonal moves.
- **Agents are not points.** Here agents may share a cell and pass through each other. Real crowds
  add local steering so that agents avoid each other, and the paths are planned with walls grown
  by the agent's radius.
- **Collinear corners.** Three corners in a straight line, or a repeated one, make extra points
  in the path. They are merged here.
- **Path through cells is not the shortest path in the plane.** The funnel straightens the given
  corridor of cells. A different corridor might allow a shorter line, which any-angle searches
  such as **Theta\*** look for.

## In practice

Real-time strategy games move hundreds of units with flow fields, often on a coarse grid of
sectors with a field per sector, so that only the sectors on the way are computed. Navigation
meshes, which cover the walkable floor with convex polygons, use the same funnel algorithm to
turn a path of polygons into straight segments, and their searches usually run A* from polygon
to polygon. **Jump point search** speeds up A* on grids where every step costs the same. Crowd
simulation in films and evacuation studies combines a global field like this with local
collision avoidance.

Stand-ins: the maps are small hand-drawn grids, agents move one cell per tick and ignore each
other, and the A* counts come from running A* separately, not from the units on screen.
