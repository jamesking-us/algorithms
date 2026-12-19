"""Crowd pathfinding with a flow field, and the funnel algorithm that straightens a path through cells.

When many agents head for the same goal, search once, backwards from the goal: a breadth-first search over
the grid gives every open cell its distance to the goal, and each cell then points to the neighbour that is
one step nearer. That field of arrows is the flow field; every agent, wherever it stands, just follows the
arrow under it. Searching from each agent with A* instead costs a search per agent. A path through cells
still turns only at right angles; the funnel algorithm pulls it tight, like a string, into the shortest line
that stays inside the cells it passes through.
"""

from collections import deque

from algoviz import TracedGrid, TracedPlane, TracedPlot, Tracer

STEPS = ((-1, 0), (0, 1), (1, 0), (0, -1))  # up, right, down, left: the order ties are broken in
ARROWS = ("↑", "→", "↓", "←")
SHARP = 3  # field samples along each side of a cell, so that cells show as blocks
Point = tuple[float, float]


def distances(cells: list[str], goal: tuple[int, int], cost: TracedGrid) -> list[list[int]]:
    """Breadth-first search from the goal. Returns each cell's number of steps to the goal (-1 if none)."""
    rows, cols = len(cells), len(cells[0])
    dist = [[-1] * cols for _ in range(rows)]
    dist[goal[0]][goal[1]] = 0
    cost.set(goal[0], goal[1], 0)
    queue = deque([goal])
    while queue:
        r, c = queue.popleft()
        for dr, dc in STEPS:
            nr, nc = r + dr, c + dc
            if 0 <= nr < rows and 0 <= nc < cols and cells[nr][nc] != "#" and dist[nr][nc] < 0:
                dist[nr][nc] = dist[r][c] + 1
                cost.set(nr, nc, dist[nr][nc])
                queue.append((nr, nc))
    return dist


def flow(dist: list[list[int]], cost: TracedGrid) -> list[list[int]]:
    """Point every reachable cell at its nearest neighbour. Returns the step index for each cell (-1 for none)."""
    rows, cols = len(dist), len(dist[0])
    arrow = [[-1] * cols for _ in range(rows)]
    for r in range(rows):
        for c in range(cols):
            if dist[r][c] <= 0:
                continue  # a wall, an unreachable cell or the goal itself
            for k, (dr, dc) in enumerate(STEPS):  # the first neighbour one step nearer the goal
                nr, nc = r + dr, c + dc
                if 0 <= nr < rows and 0 <= nc < cols and dist[nr][nc] == dist[r][c] - 1:
                    arrow[r][c] = k
                    break
            cost.set_text(r, c, ARROWS[arrow[r][c]])
    return arrow


def a_star(cells: list[str], start: tuple[int, int], goal: tuple[int, int]) -> int:
    """A* from start to goal with the Manhattan distance as the estimate. Returns how many cells it expanded.
    The open cell with the least f = g + h goes next; ties go to the smaller h, then to the earlier cell."""
    rows, cols = len(cells), len(cells[0])
    g = [[-1] * cols for _ in range(rows)]
    closed = [[False] * cols for _ in range(rows)]
    g[start[0]][start[1]] = 0
    frontier = [start]
    expanded = 0
    while frontier:
        pick = 0
        for i in range(1, len(frontier)):
            if better(frontier[i], frontier[pick], g, goal):
                pick = i
        r, c = frontier.pop(pick)
        if closed[r][c]:
            continue
        closed[r][c] = True
        expanded += 1
        if (r, c) == goal:
            break
        for dr, dc in STEPS:
            nr, nc = r + dr, c + dc
            if 0 <= nr < rows and 0 <= nc < cols and cells[nr][nc] != "#" and not closed[nr][nc]:
                if g[nr][nc] < 0 or g[r][c] + 1 < g[nr][nc]:
                    g[nr][nc] = g[r][c] + 1
                    frontier.append((nr, nc))
    return expanded


def better(a: tuple[int, int], b: tuple[int, int], g: list[list[int]], goal: tuple[int, int]) -> bool:
    """Whether open cell a goes before open cell b in A*."""
    ha = abs(a[0] - goal[0]) + abs(a[1] - goal[1])
    hb = abs(b[0] - goal[0]) + abs(b[1] - goal[1])
    fa, fb = g[a[0]][a[1]] + ha, g[b[0]][b[1]] + hb
    if fa != fb:
        return fa < fb
    if ha != hb:
        return ha < hb
    return a < b


def area2(a: Point, b: Point, c: Point) -> float:
    """Twice the signed area of triangle a, b, c: positive when c is to the left of a -> b."""
    return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])


def portals(route: list[tuple[int, int]], rows: int) -> list[tuple[Point, Point]]:
    """The edge shared by each pair of neighbouring cells on the route, as (left, right) seen walking forward.
    A cell (r, c) is the unit square centred on (c, rows - 1 - r); the route's ends are portals of one point."""
    first = (float(route[0][1]), float(rows - 1 - route[0][0]))
    edges = [(first, first)]
    for (r, c), (nr, nc) in zip(route, route[1:]):
        x, y = float(c), float(rows - 1 - r)
        dx, dy = nc - c, r - nr  # the step, with y pointing up
        mx, my = x + dx * 0.5, y + dy * 0.5  # the middle of the shared edge
        # The left end is a quarter turn anticlockwise from the step, the right end a quarter turn clockwise.
        edges.append(((mx - dy * 0.5, my + dx * 0.5), (mx + dy * 0.5, my - dx * 0.5)))
    last = (float(route[-1][1]), float(rows - 1 - route[-1][0]))
    edges.append((last, last))
    return edges


def funnel(gates: list[tuple[Point, Point]], crowd: TracedPlane, t: Tracer) -> list[Point]:
    """The simple stupid funnel algorithm: keep a funnel from the apex to the left and right sides of the gates
    passed so far; narrow it gate by gate; when one side crosses the other, its end is a corner of the path."""
    apex = left = right = gates[0][0]
    apex_at = left_at = right_at = 0
    corners = [apex]
    crowd.path("taut path", corners, state="path")
    i = 1
    while i < len(gates):
        new_left, new_right = gates[i]
        if area2(apex, right, new_right) >= 0.0:  # the right side can swing in (or stay)
            if apex == right or area2(apex, left, new_right) < 0.0:
                right, right_at = new_right, i
            else:  # it would cross the left side: the left end is a corner
                turn(corners, left, crowd)
                apex = right = left
                apex_at = right_at = left_at
                i = apex_at + 1
                continue
        if area2(apex, left, new_left) <= 0.0:  # the left side can swing in (or stay)
            if apex == left or area2(apex, right, new_left) > 0.0:
                left, left_at = new_left, i
            else:  # it would cross the right side: the right end is a corner
                turn(corners, right, crowd)
                apex = left = right
                apex_at = left_at = right_at
                i = apex_at + 1
                continue
        crowd.path("funnel", [left, apex, right], state="frontier")
        i += 1
    crowd.path("funnel", [])
    turn(corners, gates[-1][0], crowd)
    return corners


def turn(corners: list[Point], p: Point, crowd: TracedPlane) -> None:
    """Add a point to the taut path, unless it adds nothing: a repeat, or a point straight on from the last."""
    if p == corners[-1]:
        return
    if len(corners) >= 2 and area2(corners[-2], corners[-1], p) == 0.0:
        corners[-1] = p
        crowd.path("taut path", corners, state="path")
    else:
        corners.append(p)
        crowd.extend("taut path", p[0], p[1])


def length(points: list[Point]) -> float:
    """The length of a path, with square roots by Newton's method."""
    total = 0.0
    for a, b in zip(points, points[1:]):
        total += square_root((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]))
    return total


def square_root(x: float) -> float:
    """Newton's method from above: each step lands nearer the root, until it stops getting smaller."""
    if x <= 0.0:
        return 0.0
    r = x if x > 1.0 else 1.0
    while True:
        nxt = 0.5 * (r + x / r)
        if nxt >= r:
            return r
        r = nxt


def decimal(value: float) -> str:
    """The number to one decimal place, written the same way in every language."""
    tenths = int(value * 10.0 + 0.5)
    return str(tenths // 10) + "." + str(tenths % 10)


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Goal")
    t.legend("frontier", "Funnel")
    t.legend("path", "Taut path")
    t.legend("visited", "Cells walked")
    t.legend("rejected", "Wall")
    cells = input["map"]
    rows, cols = len(cells), len(cells[0])
    goal = next((r, c) for r in range(rows) for c in range(cols) if cells[r][c] == "G")
    agents = [(name, r, c) for name in "ABCDEF" for r in range(rows) for c in range(cols) if cells[r][c] == name]
    cost = t.grid("cost", {"cells": cells})
    crowd = t.plane("crowd", {"x_min": -0.5, "x_max": cols - 0.5, "y_min": -0.5, "y_max": rows - 0.5})
    for r in range(rows):  # each run of wall cells along a row is one shaded rectangle
        c = 0
        while c < cols:
            if cells[r][c] != "#":
                c += 1
                continue
            end = c
            while end + 1 < cols and cells[r][end + 1] == "#":
                end += 1
            y = rows - 1 - r
            crowd.path(f"wall {r + 1}.{c + 1}", [(c - 0.5, y - 0.5), (end + 0.5, y - 0.5), (end + 0.5, y + 0.5),
                                                 (c - 0.5, y + 0.5)], state="rejected", fill=True)
            c = end + 1
    crowd.mark(crowd.add(goal[1], rows - 1 - goal[0], "goal", "diamond"), "target")
    dots = [crowd.add(c, rows - 1 - r, name) for name, r, c in agents]
    cost.mark(goal[0], goal[1], "target")

    t.note("One breadth-first search, outwards from the goal, gives every cell its distance to the goal")
    dist = distances(cells, goal, cost)
    searched = sum(1 for row in dist for d in row if d >= 0)
    crowd.set_field(SHARP * cols, SHARP * rows,
                    lambda x, y: dist[rows - 1 - min(rows - 1, int(y + 0.5))][min(cols - 1, int(x + 0.5))])
    t.note("Each cell points to its nearest neighbour: the flow field")
    arrow = flow(dist, cost)

    t.note("Every agent follows the arrow under it, all at once")
    where = [(r, c) for _, r, c in agents]
    route = [where[0]]
    moving = True
    tick = 0
    while moving:
        moving = False
        tick += 1
        for k in range(len(agents)):
            r, c = where[k]
            if dist[r][c] > 0:
                dr, dc = STEPS[arrow[r][c]]
                where[k] = (r + dr, c + dc)
                crowd.move(dots[k], c + dc, rows - 1 - (r + dr))
                moving = True
                if k == 0:
                    route.append(where[k])
        t.set("tick", tick)

    chart = t.plot("cells searched", ["A* for each agent"], "agents", "cells", steps=["A* for each agent"])
    chart.reference("one flow field", searched)
    total = 0
    chart.add("A* for each agent", 0, 0)
    for k, (name, r, c) in enumerate(agents):
        total += a_star(cells, (r, c), goal)
        chart.add("A* for each agent", k + 1, total)
    t.set("flow field cells", searched)
    t.set("A* cells", total)

    name = agents[0][0]
    t.note(f"Agent {name} walked {len(route) - 1} steps along cell centres; pull that path tight")
    crowd.path("cells walked", [(c, rows - 1 - r) for r, c in route], state="visited")
    corners = funnel(portals(route, rows), crowd, t)
    bends = len(corners) - 2
    t.note(f"Taut path: {bends} {'corner' if bends == 1 else 'corners'}, {decimal(length(corners))} long "
           f"instead of {len(route) - 1}")
