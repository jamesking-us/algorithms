"""Jump point search: A* on a uniform grid that skips over the cells where every best path looks the same."""

from algoviz import TracedGrid, Tracer

STRAIGHT, DIAGONAL = 10, 14  # the cost of one step: 14 is close to 10·√2
COMPASS = [(-1, 0), (0, 1), (1, 0), (0, -1), (-1, 1), (1, 1), (1, -1), (-1, -1)]  # the four straight steps, then the diagonals


def octile(grid: TracedGrid, a: int, b: int) -> int:
    """The cost from a to b if there were no walls: diagonal steps while both coordinates differ, straight ones after."""
    rows = abs(grid.row(a) - grid.row(b))
    cols = abs(grid.col(a) - grid.col(b))
    return STRAIGHT * max(rows, cols) + (DIAGONAL - STRAIGHT) * min(rows, cols)


def is_open(grid: TracedGrid, r: int, c: int) -> bool:
    return 0 <= r < grid.rows() and 0 <= c < grid.cols() and not grid.is_wall(r, c)


def can_step(grid: TracedGrid, r: int, c: int, dr: int, dc: int) -> bool:
    """Whether a step from (r, c) in direction (dr, dc) is allowed. A diagonal step may not cut a corner:
    both cells it passes between must be open."""
    return is_open(grid, r + dr, c + dc) and is_open(grid, r + dr, c) and is_open(grid, r, c + dc)


def forced(grid: TracedGrid, r: int, c: int, dr: int, dc: int, side: int) -> bool:
    """After a straight step (dr, dc) into (r, c): must the cell beside it, on the given side (1 or -1), be reached through here?

    It must if it is open and the cell behind it is a wall: then nothing could step to it
    diagonally from the cell we came from.
    """
    beside_r, beside_c = r + side * dc, c + side * dr
    return is_open(grid, beside_r, beside_c) and not is_open(grid, beside_r - dr, beside_c - dc)


class JumpPointSearch:
    """One search on one grid, with the cells it has shown so far."""

    def __init__(self, grid: TracedGrid, t: Tracer, goal: int) -> None:
        self.grid = grid
        self.t = t
        self.goal = goal
        self.shown = [False] * grid.size()  # cells that already have a colour: scanned, queued or the goal
        self.shown[goal] = True
        self.scanned = 0  # how many cells the scans have passed over
        self.expanded = 0  # how many cells have been taken off the queue and expanded
        self.explained = [False, False]  # whether a straight and a diagonal jump point have been explained yet

    def jump(self, r: int, c: int, dr: int, dc: int) -> int:
        """Scan from (r, c) in direction (dr, dc) and return the first jump point, or -1 if the scan ends at a wall.

        A jump point is the goal, a cell with a forced neighbour, or a cell on a diagonal from
        which a straight scan finds one of those.
        """
        while can_step(self.grid, r, c, dr, dc):
            r += dr
            c += dc
            cell = self.grid.cell(r, c)
            if cell == self.goal:
                return cell
            if dr == 0 or dc == 0:
                if forced(self.grid, r, c, dr, dc, 1) or forced(self.grid, r, c, dr, dc, -1):
                    return cell
            elif self.jump(r, c, dr, 0) != -1:
                return cell
            elif self.jump(r, c, 0, dc) != -1:
                return cell
            self.pass_over(cell)
        return -1

    def pass_over(self, cell: int) -> None:
        """Show that a scan went through a cell without stopping: it never enters the queue from this direction."""
        if not self.shown[cell]:
            self.shown[cell] = True
            self.scanned += 1
            self.grid.mark_cell(cell, "visited")

    def directions(self, cell: int, parent: int) -> list[tuple[int, int]]:
        """The directions worth scanning from a cell, given the jump point it was reached from.

        Every other direction leads to cells that are reached at least as cheaply without
        passing through this cell.
        """
        if parent == -1:
            return COMPASS
        r, c = self.grid.row(cell), self.grid.col(cell)
        dr = sign(r - self.grid.row(parent))
        dc = sign(c - self.grid.col(parent))
        if dr != 0 and dc != 0:
            return [(dr, 0), (0, dc), (dr, dc)]
        result = [(dr, dc)]
        for side in (1, -1):
            if forced(self.grid, r, c, dr, dc, side):
                result.append((side * dc, side * dr))
                result.append((dr + side * dc, dc + side * dr))
        return result

    def search(self, start: int) -> list[int]:
        """Return the cells of a cheapest path from start to the goal, or [] if there is none."""
        grid, goal = self.grid, self.goal
        cost = [-1] * grid.size()
        parent = [-1] * grid.size()
        done = [False] * grid.size()
        open_set = self.t.priority_queue("open", of="grid")

        grid.mark_cell(goal, "target")
        cost[start] = 0
        self.shown[start] = True
        grid.set_cell(start, 0)
        grid.mark_cell(start, "frontier")
        open_set.push(start, octile(grid, start, goal))

        while not open_set.empty():
            u = open_set.pop()
            if done[u]:
                continue  # a stale entry: u was expanded earlier at a lower cost
            done[u] = True
            self.expanded += 1
            self.t.set("expanded", self.expanded)
            grid.mark_cell(u, "active")
            if u == goal:
                break
            for dr, dc in self.directions(u, parent[u]):
                self.t.set("scan", compass_name(dr, dc))
                v = self.jump(grid.row(u), grid.col(u), dr, dc)
                if v == -1 or done[v]:
                    continue
                self.explain(v, dr, dc)
                candidate = cost[u] + octile(grid, u, v)
                if cost[v] == -1 or candidate < cost[v]:
                    cost[v] = candidate
                    parent[v] = u
                    self.shown[v] = True
                    grid.set_cell(v, candidate)
                    grid.mark_cell(v, "frontier")
                    open_set.push(v, candidate + octile(grid, v, goal))
            grid.mark_cell(u, "done")

        if not done[goal]:
            self.t.note("The open set is empty: there is no route to the goal")
            return []
        self.t.set("path cost", cost[goal])
        return self.mark_path(parent)

    def explain(self, v: int, dr: int, dc: int) -> None:
        """Say why a scan stopped at v, the first time a straight scan stops and the first time a diagonal one does."""
        kind = 0 if dr == 0 or dc == 0 else 1
        if v == self.goal or self.explained[kind]:
            return
        self.explained[kind] = True
        where = f"({self.grid.row(v)}, {self.grid.col(v)})"
        if kind == 0:
            self.t.note(
                f"The scan stops at {where}: a wall hides the cell beside it from the cells behind, "
                "so a best path to that cell may have to turn here"
            )
        else:
            self.t.note(
                f"The diagonal scan stops at {where}: a straight scan from it reaches the goal or a cell "
                "where a path may turn, so a best path may leave the diagonal here"
            )

    def mark_path(self, parent: list[int]) -> list[int]:
        """Walk back from the goal through the jump points, filling in the cells between them."""
        grid = self.grid
        path = [self.goal]
        cell = self.goal
        while parent[cell] != -1:
            previous = parent[cell]
            r, c = grid.row(cell), grid.col(cell)
            dr = sign(grid.row(previous) - r)
            dc = sign(grid.col(previous) - c)
            while cell != previous:
                r += dr
                c += dc
                cell = grid.cell(r, c)
                path.append(cell)
        path.reverse()
        for cell in path:
            grid.mark_cell(cell, "path")
        return path


def sign(x: int) -> int:
    return (x > 0) - (x < 0)


def compass_name(dr: int, dc: int) -> str:
    vertical = ["north", "", "south"][dr + 1]
    horizontal = ["west", "", "east"][dc + 1]
    return vertical + ("-" if vertical and horizontal else "") + horizontal


def a_star_expansions(grid: TracedGrid, t: Tracer, start: int, goal: int) -> int:
    """How many cells plain A* takes off its queue on the same map, with the same costs and the same estimate.

    It uses one of the tracer's queues so that ties are broken the same way in every language.
    """
    cost = [-1] * grid.size()
    done = [False] * grid.size()
    queue = t.priority_queue("a-star")
    cost[start] = 0
    queue.push(start, octile(grid, start, goal))
    expanded = 0
    while not queue.empty():
        u = queue.pop()
        if done[u]:
            continue
        done[u] = True
        expanded += 1
        if u == goal:
            break
        r, c = grid.row(u), grid.col(u)
        for dr, dc in COMPASS:
            if can_step(grid, r, c, dr, dc):
                v = grid.cell(r + dr, c + dc)
                candidate = cost[u] + (STRAIGHT if dr == 0 or dc == 0 else DIAGONAL)
                if cost[v] == -1 or candidate < cost[v]:
                    cost[v] = candidate
                    queue.push(v, candidate + octile(grid, v, goal))
    return expanded


def jump_point_search(grid: TracedGrid, t: Tracer, start: int, goal: int) -> list[int]:
    """Return the cells of a cheapest path from start to goal, or [] if there is none.

    Steps go to any of the eight neighbours; a diagonal step may not cut a corner.
    """
    search = JumpPointSearch(grid, t, goal)
    path = search.search(start)
    t.pause()  # the comparison is not part of the search: run it without recording
    plain = a_star_expansions(grid, t, start, goal)
    t.resume()
    t.note(
        f"Jump point search took {search.expanded} cells off its queue and scanned {search.scanned}. "
        f"A* on the same map takes {plain} cells off its queue"
    )
    return path


def run(input: dict, t: Tracer) -> None:
    grid = t.grid("grid", input["grid"])
    jump_point_search(grid, t, grid.cell(*input["start"]), grid.cell(*input["goal"]))
