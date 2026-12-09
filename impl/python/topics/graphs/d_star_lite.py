"""D* Lite: plan backwards from the goal, then, when a wall appears, repair only the costs that it changed."""

from algoviz import TracedGrid, Tracer

INFINITY = 1_000_000  # the cost of a cell with no route to the goal; shown as an empty cell
SCALE = 100  # a key [k1, k2] goes into the queue as the one number k1 * SCALE + k2 (every k2 here is below 100)


def plus(a: int, b: int) -> int:
    """a + b, where anything plus infinity is infinity."""
    return INFINITY if a >= INFINITY or b >= INFINITY else a + b


class DStarLite:
    """The planner. g is a cell's cost to the goal as last worked out; rhs is what its neighbours say it should be.

    A cell whose two numbers differ is inconsistent and waits in the queue. Search runs from the
    goal towards the robot, so a cost is the length of the best route from the cell to the goal.
    """

    def __init__(self, grid: TracedGrid, rhs_grid: TracedGrid, t: Tracer, start: int, goal: int, blocked: list[bool]):
        self.grid = grid  # shows g; the search and the robot are drawn here
        self.rhs_grid = rhs_grid  # shows rhs
        self.t = t
        self.start = start  # where the robot is
        self.goal = goal
        self.blocked = blocked  # walls that appeared after the map was drawn
        self.g = [INFINITY] * grid.size()
        self.rhs = [INFINITY] * grid.size()
        self.queued = [False] * grid.size()
        self.queued_key = [0] * grid.size()
        self.open = t.priority_queue("open", of="g")
        self.km = 0  # how far the robot has moved since the first search: keeps old keys comparable
        self.expanded = 0
        self.expanded_state = "visited"  # the colour of a cell expanded by this search
        self.shown = ["idle"] * grid.size()  # each cell's search colour, under the robot's plan
        self.walked = [False] * grid.size()
        self.set_rhs(goal, 0)
        self.update_vertex(goal)

    # -- costs ----------------------------------------------------------------------------------

    def h(self, a: int, b: int) -> int:
        """The Manhattan distance: never more than the true number of steps."""
        grid = self.grid
        return abs(grid.row(a) - grid.row(b)) + abs(grid.col(a) - grid.col(b))

    def cost(self, a: int, b: int) -> int:
        """The cost of a step between neighbouring cells: 1, or infinity into or out of a new wall."""
        return INFINITY if self.blocked[a] or self.blocked[b] else 1

    def key(self, s: int) -> int:
        """The queue key [min(g, rhs) + h(robot, s) + km, min(g, rhs)], packed into one number."""
        m = min(self.g[s], self.rhs[s])
        return (m + self.h(self.start, s) + self.km) * SCALE + m

    def best_rhs(self, s: int) -> int:
        """rhs as its definition says: the cheapest step to a neighbour plus that neighbour's g."""
        n = self.next_step(s)
        return INFINITY if n == -1 else plus(self.cost(s, n), self.g[n])

    # -- what is shown ----------------------------------------------------------------------------

    def set_g(self, s: int, value: int) -> None:
        self.g[s] = value
        if value == INFINITY:
            self.grid.clear(self.grid.row(s), self.grid.col(s))
        else:
            self.grid.set_cell(s, value)

    def set_rhs(self, s: int, value: int) -> None:
        self.rhs[s] = value
        if value == INFINITY:
            self.rhs_grid.clear(self.rhs_grid.row(s), self.rhs_grid.col(s))
        else:
            self.rhs_grid.set_cell(s, value)

    def paint(self, s: int, state: str) -> None:
        """Colour a cell by what the search did to it, unless the robot, the goal or a new wall is there."""
        self.shown[s] = state
        if s != self.start and s != self.goal and not self.walked[s] and not self.blocked[s]:
            self.grid.mark_cell(s, state)

    # -- the algorithm -----------------------------------------------------------------------------

    def update_vertex(self, u: int) -> None:
        """Put u in the queue if it is inconsistent, with its current key; forget it if it is not."""
        if self.g[u] != self.rhs[u]:
            k = self.key(u)
            if not self.queued[u] or self.queued_key[u] != k:
                self.queued[u] = True
                self.queued_key[u] = k
                self.open.push(u, k)
                self.paint(u, "frontier")
        elif self.queued[u]:
            self.queued[u] = False  # its entry stays in the queue, out of date, and is dropped when it comes up

    def compute_shortest_path(self) -> None:
        """Expand inconsistent cells in key order until the robot's cell is consistent and no key is smaller."""
        self.expanded = 0
        while not self.open.empty() and (
            self.open.min_priority() < self.key(self.start) or self.rhs[self.start] > self.g[self.start]
        ):
            k_old = self.open.min_priority()
            u = self.open.pop()
            if not self.queued[u] or self.queued_key[u] != k_old:
                continue  # an out-of-date entry
            k_new = self.key(u)
            if k_old < k_new:
                self.queued_key[u] = k_new  # the robot has moved since u was queued: queue it again, later
                self.open.push(u, k_new)
            elif self.g[u] > self.rhs[u]:
                # Overconsistent: a cheaper route was found. Settle it and tell the neighbours.
                self.queued[u] = False
                self.set_g(u, self.rhs[u])
                self.expanded += 1
                self.paint(u, self.expanded_state)
                for s in self.grid.neighbors(u):
                    candidate = plus(self.cost(s, u), self.g[u])
                    if s != self.goal and candidate < self.rhs[s]:
                        self.set_rhs(s, candidate)
                    self.update_vertex(s)
            else:
                # Underconsistent: the route u relied on got dearer. Forget g, and recheck whoever relied on u.
                g_old = self.g[u]
                self.set_g(u, INFINITY)
                self.expanded += 1
                self.paint(u, self.expanded_state)
                for s in self.grid.neighbors(u):
                    if s != self.goal and self.rhs[s] == plus(self.cost(s, u), g_old):
                        self.set_rhs(s, self.best_rhs(s))
                    self.update_vertex(s)
                self.update_vertex(u)
        self.t.set("expanded", self.expanded)

    def add_wall(self, b: int) -> None:
        """A wall appears at b: every step into or out of b now costs infinity. Fix the rhs of the cells this touches."""
        g_b = self.g[b]
        self.blocked[b] = True
        self.grid.mark_cell(b, "rejected")
        self.rhs_grid.mark_cell(b, "rejected")
        for s in self.grid.neighbors(b):
            before = INFINITY if self.blocked[s] else 1  # what the step from s into b cost until now
            if s != self.goal and self.rhs[s] == plus(before, g_b):
                self.set_rhs(s, self.best_rhs(s))  # s's best step was into b
            self.update_vertex(s)
        if self.rhs[b] != INFINITY:
            self.set_rhs(b, INFINITY)  # no step out of b is possible any more
        self.update_vertex(b)

    def next_step(self, s: int) -> int:
        """The neighbour with the cheapest step plus cost to the goal, or -1 if every one is infinite. Untraced."""
        grid = self.grid
        r, c = grid.row(s), grid.col(s)
        best, best_cost = -1, INFINITY
        for nr, nc in ((r - 1, c), (r, c + 1), (r + 1, c), (r, c - 1)):
            if 0 <= nr < grid.rows() and 0 <= nc < grid.cols() and not grid.is_wall(nr, nc):
                n = grid.cell(nr, nc)
                through = plus(self.cost(s, n), self.g[n])
                if through < best_cost:
                    best, best_cost = n, through
        return best

    def plan(self) -> list[int]:
        """The cells from the robot to the goal, always taking the next step."""
        cells = [self.start]
        while cells[-1] != self.goal:
            cells.append(self.next_step(cells[-1]))
        return cells

    def show_plan(self, cells: list[int], state: str | None) -> None:
        """Draw the robot's plan, or with state None put back the search colours under it."""
        for s in cells:
            if s != self.start and s != self.goal and not self.walked[s]:
                self.grid.mark_cell(s, state if state is not None else self.shown[s])


def from_scratch(grid: TracedGrid, rhs_grid: TracedGrid, t: Tracer, start: int, goal: int, blocked: list[bool]) -> int:
    """How many cells a new search on the changed map would expand. Run without recording."""
    t.pause()
    planner = DStarLite(grid, rhs_grid, t, start, goal, list(blocked))
    planner.compute_shortest_path()
    t.resume()
    return planner.expanded


def d_star_lite(grid: TracedGrid, rhs_grid: TracedGrid, t: Tracer, start: int, goal: int, changes: list[tuple[int, list[int]]]) -> list[int]:
    """Move a robot from start to goal, replanning when new walls appear. Returns the cells it walked through.

    `changes` lists, for a number of moves, the cells that become walls once the robot has made that many.
    """
    planner = DStarLite(grid, rhs_grid, t, start, goal, [False] * grid.size())
    grid.mark_cell(goal, "target")
    rhs_grid.mark_cell(goal, "target")
    grid.mark_cell(start, "pivot")
    planner.compute_shortest_path()
    planned = planner.plan() if planner.rhs[start] != INFINITY else []
    planner.show_plan(planned, "path")
    walked = [start]
    last = start
    moves = 0
    while planner.start != goal:
        if planner.rhs[planner.start] == INFINITY:
            t.note("rhs of the robot's cell is infinite: no route to the goal is left")
            break
        step = planner.next_step(planner.start)
        planner.walked[planner.start] = True
        grid.mark_cell(planner.start, "done")
        planner.start = step
        grid.mark_cell(step, "pivot")
        walked.append(step)
        moves += 1
        t.set("moves", moves)
        new_walls = [cell for after, cells in changes if after == moves for cell in cells]
        if not new_walls or step == goal:
            continue
        t.note("The robot sees new walls: every step into one now costs infinity. Repair the plan instead of starting again")
        planner.show_plan(planned, None)
        planner.km += planner.h(last, planner.start)
        last = planner.start
        t.set("km", planner.km)
        for b in new_walls:
            if b != planner.start and b != goal and not planner.blocked[b] and not grid.is_wall(grid.row(b), grid.col(b)):
                planner.add_wall(b)
        planner.expanded_state = "tree"
        planner.compute_shortest_path()
        fresh = from_scratch(grid, rhs_grid, t, planner.start, goal, planner.blocked)
        t.note(f"Cells expanded to repair the plan: {planner.expanded}. A new search from scratch would expand {fresh}")
        planned = planner.plan() if planner.rhs[planner.start] != INFINITY else []
        planner.show_plan(planned, "path")
    return walked


def run(input: dict, t: Tracer) -> None:
    t.legend("pivot", "Robot")
    t.legend("done", "Walked")
    t.legend("rejected", "New wall")
    t.legend("visited", "Expanded")
    t.legend("tree", "Repaired")
    grid = t.grid("g", input["grid"])
    rhs_grid = t.grid("rhs", input["grid"])
    changes = [(change["after"], [grid.cell(r, c) for r, c in change["walls"]]) for change in input["changes"]]
    d_star_lite(grid, rhs_grid, t, grid.cell(*input["start"]), grid.cell(*input["goal"]), changes)
