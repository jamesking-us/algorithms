"""Value iteration: find how much every cell of a grid world is worth by repeating one local update."""

from algoviz import TracedGrid, Tracer


def hundredths(value: float) -> int:
    """A value as a whole number of hundredths, rounded to the nearest: the cells on screen hold integers."""
    if value < 0:
        return -int(-value * 100.0 + 0.5)
    return int(value * 100.0 + 0.5)


def sweep(
    world: TracedGrid, values: list[float], goal: int, pit: int, step_reward: float, discount: float
) -> float:
    """Apply the Bellman update once to every cell, in place. Returns the largest change it made."""
    largest = 0.0
    for cell in range(world.size()):
        if cell == goal or cell == pit or world.is_wall(world.row(cell), world.col(cell)):
            continue  # the values of the two exits are given, and a wall has none
        world.mark_cell(cell, "active")
        moves = 0
        best = 0.0
        for neighbour in world.neighbors(cell):
            # A move earns the step reward now and the neighbour's value, discounted, from then on.
            worth = step_reward + discount * values[neighbour]
            if moves == 0 or worth > best:
                best = worth
            moves += 1
        if moves > 0:
            change = best - values[cell]
            if change < 0:
                change = -change
            largest = max(largest, change)
            values[cell] = best
            world.set_cell(cell, hundredths(best))
        world.mark_cell(cell, "idle")
    return largest


def value_iteration(
    world: TracedGrid,
    goal: int,
    pit: int,
    step_reward: float,
    discount: float,
    tolerance: float,
    max_sweeps: int,
    t: Tracer,
) -> list[float]:
    """Return the value of every cell: the best total of discounted rewards that can be collected from it.

    Reaching the goal is worth +1 and falling into the pit -1, and either ends the game. Moves
    always succeed. The first sweep is shown cell by cell, later ones only by their results.
    """
    chart = t.plot("change", ["largest change"], "sweep", "largest change")
    values = [0.0] * world.size()
    values[goal] = 1.0
    world.set_cell(goal, 100)
    world.mark_cell(goal, "target")
    values[pit] = -1.0
    world.set_cell(pit, -100)
    world.mark_cell(pit, "rejected")

    sweeps = 0
    while True:
        before = list(values)
        change = sweep(world, values, goal, pit, step_reward, discount)
        sweeps += 1
        if sweeps > 1:
            t.resume()
            for cell in range(world.size()):
                if hundredths(values[cell]) != hundredths(before[cell]):
                    world.set_cell(cell, hundredths(values[cell]))  # what the sweep changed, unrecorded
        t.set("sweep", sweeps)
        chart.add("largest change", sweeps, change)
        if change < tolerance:
            t.note(
                f"The largest change is below the tolerance: the values have settled after {sweeps} sweeps"
            )
            break
        if sweeps == max_sweeps:
            t.note(f"Stopped at the limit of {max_sweeps} sweeps: the values were still changing")
            break
        if sweeps == 1:
            t.note(
                "Later sweeps repeat exactly these steps. From here on only the result of each sweep is shown"
            )
        t.pause()  # the next sweep runs, but its steps are not recorded
    return values


def greedy_path(
    world: TracedGrid, values: list[float], start: int, goal: int, pit: int, t: Tracer
) -> list[int]:
    """Follow the best move from the start until the game ends. Returns the cells passed through."""
    path = [start]
    on_path = [False] * world.size()
    cell = start
    while cell != goal and cell != pit:
        on_path[cell] = True
        world.mark_cell(cell, "path")
        best = -1
        for neighbour in world.neighbors(cell):
            # Every move earns the same step reward, so the best move is to the most valuable neighbour.
            if best == -1 or values[neighbour] > values[best]:
                best = neighbour
        if best == -1 or on_path[best]:
            t.note(
                "The best moves from the start go round in a circle: nothing makes an exit better than wandering"
            )
            return path
        cell = best
        path.append(cell)
    if cell == goal:
        t.note(f"The best moves from the start reach the goal in {len(path) - 1} steps")
    else:
        t.note(
            f"The best moves from the start end in the pit after {len(path) - 1} steps: every other way costs more"
        )
    return path


def run(input: dict, t: Tracer) -> None:
    world = t.grid("world", input["world"])
    start = world.cell(*input["start"])
    goal = world.cell(*input["goal"])
    pit = world.cell(*input["pit"])
    values = value_iteration(
        world, goal, pit, input["step_reward"], input["discount"], input["tolerance"], input["max_sweeps"], t
    )
    greedy_path(world, values, start, goal, pit, t)
