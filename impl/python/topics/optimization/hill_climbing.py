"""Hill climbing: keep stepping to the highest neighbouring position until no neighbour is higher."""

from algoviz import Prng, TracedPlane, Tracer, fmath

# Where the neighbours of a position lie, in steps: north, east, south and west, then the four diagonals.
DIRECTIONS = [(0, 1), (1, 0), (0, -1), (-1, 0), (1, 1), (1, -1), (-1, -1), (-1, 1)]


def height(hills: list[list[float]], x: float, y: float) -> float:
    """The landscape: a sum of smooth hills. This is what the climber tries to raise."""
    total = 0.0
    for cx, cy, tall, wide in hills:
        dx = x - cx
        dy = y - cy
        total += tall * fmath.exp(-(dx * dx + dy * dy) / (2.0 * wide * wide))
    return total


def climb(
    plane: TracedPlane, t: Tracer, hills: list[list[float]], climber: int, trail: str, step: float,
    directions: int,
) -> float:
    """Move the climber uphill until it stands on a local maximum. Return the height it reaches."""
    here = height(hills, plane.x(climber), plane.y(climber))
    while True:
        t.set("height", here)
        # Look one step away in each direction and remember the highest neighbour that beats this position.
        best = -1
        best_height = here
        neighbours = []
        for dx, dy in DIRECTIONS[:directions]:
            x = plane.x(climber) + dx * step
            y = plane.y(climber) + dy * step
            if x < plane.x_min() or x > plane.x_max() or y < plane.y_min() or y > plane.y_max():
                continue  # there is no ground beyond the edge
            neighbour = plane.add(x, y)
            plane.probe(neighbour)
            neighbours.append(neighbour)
            there = height(hills, x, y)
            if there > best_height:
                best = neighbour
                best_height = there

        if best == -1:
            t.note("No neighbour is higher: this is a local maximum")
            plane.remove_all(neighbours)
            return here
        plane.mark(best, "active")
        plane.move(climber, plane.x(best), plane.y(best))
        plane.extend(trail, plane.x(best), plane.y(best))
        plane.remove_all(neighbours)
        here = best_height


def hill_climbing(
    plane: TracedPlane, t: Tracer, hills: list[list[float]], start: tuple[float, float],
    step: float, directions: int, restarts: int, prng: Prng,
) -> tuple[float, float]:
    """Climb from the start, then from `restarts` random places. Return the highest position reached."""
    x, y = start
    best = -1
    best_height = 0.0
    for attempt in range(restarts + 1):
        if attempt > 0:
            # A restart: begin again somewhere chosen at random.
            t.set("climb", attempt + 1)
            x = plane.x_min() + prng.next_double() * (plane.x_max() - plane.x_min())
            y = plane.y_min() + prng.next_double() * (plane.y_max() - plane.y_min())
        climber = plane.add(x, y, label="climber")
        plane.probe(climber)
        trail = "trail" if attempt == 0 else f"trail {attempt + 1}"
        plane.path(trail, [(x, y)])
        reached = climb(plane, t, hills, climber, trail, step, directions)

        # Keep whichever climber stands higher: the best so far, or this one.
        if best == -1 or reached > best_height:
            if best != -1:
                plane.remove(best)
            best = climber
            best_height = reached
            plane.mark(best, "done")
        else:
            plane.remove(climber)
        t.set("best height", best_height)

    plane.mark(best, "path")
    return plane.x(best), plane.y(best)


def run(input: dict, t: Tracer) -> None:
    hills = input["hills"]
    plane = t.plane("landscape", input["plane"])
    plane.set_field(33, 33, lambda x, y: height(hills, x, y), relief=True)
    hill_climbing(
        plane, t, hills, (input["start"][0], input["start"][1]), input["step"], input["directions"],
        input["restarts"], Prng(input["seed"]),
    )
