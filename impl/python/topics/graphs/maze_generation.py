"""Maze generation: carve a perfect maze out of solid rock, by random depth-first search or by Prim's algorithm.

Rooms are the cells on odd rows and odd columns. The cell between two neighbouring rooms is
the wall that separates them, and carving it joins the two rooms. Every other cell stays rock.
"""

from algoviz import Prng, TracedGrid, Tracer


def rooms_next_to(maze: TracedGrid, room: int) -> list[int]:
    """The rooms above, right of, below and left of this one: two cells away, inside the border."""
    r, c = maze.row(room), maze.col(room)
    steps = ((r - 2, c), (r, c + 2), (r + 2, c), (r, c - 2))
    return [maze.cell(nr, nc) for nr, nc in steps if 0 < nr < maze.rows() - 1 and 0 < nc < maze.cols() - 1]


def wall_between(a: int, b: int) -> int:
    """The cell halfway between two neighbouring rooms."""
    return (a + b) // 2


def carve_by_backtracking(maze: TracedGrid, t: Tracer, prng: Prng) -> list[bool]:
    """Random depth-first search: dig into a random unvisited neighbour; at a dead end, back up.

    Returns, for every cell, whether it has been carved open.
    """
    open_cell = [False] * maze.size()
    stack = t.stack("stack", of="maze")
    start = maze.cell(1, 1)
    open_cell[start] = True
    maze.mark_cell(start, "frontier")
    stack.push(start)

    while not stack.empty():
        room = stack.top()
        unvisited = [other for other in rooms_next_to(maze, room) if not open_cell[other]]
        if unvisited:
            other = unvisited[prng.next_int(len(unvisited))]
            wall = wall_between(room, other)
            open_cell[wall] = True
            maze.mark_cell(wall, "frontier")
            open_cell[other] = True
            maze.mark_cell(other, "frontier")
            stack.push(other)
        else:
            stack.pop()  # a dead end: nothing new to reach from here
            maze.mark_cell(room, "visited")
            if not stack.empty():
                maze.mark_cell(wall_between(room, stack.top()), "visited")
    return open_cell


def add_room(maze: TracedGrid, room: int, open_cell: list[bool], candidates: list[tuple[int, int]]) -> None:
    """Prim: take a room into the maze, and note each wall that now separates the maze from rock."""
    open_cell[room] = True
    maze.mark_cell(room, "visited")
    for other in rooms_next_to(maze, room):
        if not open_cell[other]:
            wall = wall_between(room, other)
            maze.mark_cell(wall, "frontier")
            candidates.append((wall, other))


def carve_by_prim(maze: TracedGrid, prng: Prng) -> list[bool]:
    """Randomised Prim: keep every wall between the maze and the rock outside it, and open a random one.

    Returns, for every cell, whether it has been carved open.
    """
    open_cell = [False] * maze.size()
    candidates: list[tuple[int, int]] = []  # (wall, the room behind it), for every wall on the edge of the maze

    add_room(maze, maze.cell(1, 1), open_cell, candidates)
    while candidates:
        k = prng.next_int(len(candidates))
        wall, room = candidates[k]
        candidates[k] = candidates[-1]  # remove entry k: move the last one into its place
        candidates.pop()
        if open_cell[room]:
            maze.mark_cell(wall, "rejected")  # the room behind it has joined since: opening this would make a loop
        else:
            open_cell[wall] = True
            maze.mark_cell(wall, "visited")
            add_room(maze, room, open_cell, candidates)
    return open_cell


def count_dead_ends(maze: TracedGrid, open_cell: list[bool]) -> int:
    """Rooms with exactly one way out."""
    dead_ends = 0
    for r in range(1, maze.rows() - 1, 2):
        for c in range(1, maze.cols() - 1, 2):
            exits = [open_cell[maze.cell(r - 1, c)], open_cell[maze.cell(r, c + 1)],
                     open_cell[maze.cell(r + 1, c)], open_cell[maze.cell(r, c - 1)]]
            if exits.count(True) == 1:
                dead_ends += 1
    return dead_ends


def run(input: dict, t: Tracer) -> None:
    maze = t.grid("maze", input["grid"])
    prng = Prng(input["seed"])
    if input["algorithm"] == "prim":
        open_cell = carve_by_prim(maze, prng)
    else:
        open_cell = carve_by_backtracking(maze, t, prng)
    rooms = (maze.rows() // 2) * (maze.cols() // 2)
    t.set("rooms", rooms)
    t.set("walls opened", open_cell.count(True) - rooms)
    t.set("dead ends", count_dead_ends(maze, open_cell))
