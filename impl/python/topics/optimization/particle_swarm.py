"""Particle swarm: particles fly over a landscape, each drawn to its own best find and to the swarm's."""

from algoviz import Prng, TracedPlane, TracedPlot, Tracer, fmath


def height(hills: list[list[float]], x: float, y: float) -> float:
    """The landscape: a sum of smooth hills. This is what the swarm tries to raise."""
    total = 0.0
    for cx, cy, tall, wide in hills:
        dx = x - cx
        dy = y - cy
        total += tall * fmath.exp(-(dx * dx + dy * dy) / (2.0 * wide * wide))
    return total


def particle_swarm(
    plane: TracedPlane, chart: TracedPlot, t: Tracer, hills: list[list[float]], size: int, iterations: int,
    inertia: float, cognitive: float, social: float, prng: Prng,
) -> tuple[float, float]:
    """Return the best position any particle visited."""
    particles = []
    vx = [0.0] * size
    vy = [0.0] * size
    # Each particle remembers the best place it has been. The leader is the particle whose
    # memory is the highest of all, so its memory is the swarm's best.
    best_x = []
    best_y = []
    best_height = []
    leader = 0
    total = 0.0
    for i in range(size):
        x = plane.x_min() + prng.next_double() * (plane.x_max() - plane.x_min())
        y = plane.y_min() + prng.next_double() * (plane.y_max() - plane.y_min())
        particle = plane.add(x, y)
        plane.probe(particle)
        particles.append(particle)
        best_x.append(x)
        best_y.append(y)
        best_height.append(height(hills, x, y))
        total += best_height[i]
        if best_height[i] > best_height[leader]:
            leader = i
    plane.mark(particles[leader], "active")
    best = plane.add(best_x[leader], best_y[leader], label="best", shape="diamond")
    chart.add("best", 0, best_height[leader])
    chart.add("mean", 0, total / size)

    for iteration in range(1, iterations + 1):
        t.set("iteration", iteration)
        total = 0.0
        for i in range(size):
            x = plane.x(particles[i])
            y = plane.y(particles[i])
            # New velocity: some of the old one, plus a random pull towards the particle's
            # own best place, plus a random pull towards the swarm's best place.
            own = prng.next_double()
            swarm = prng.next_double()
            vx[i] = (
                inertia * vx[i]
                + cognitive * own * (best_x[i] - x)
                + social * swarm * (best_x[leader] - x)
            )
            own = prng.next_double()
            swarm = prng.next_double()
            vy[i] = (
                inertia * vy[i]
                + cognitive * own * (best_y[i] - y)
                + social * swarm * (best_y[leader] - y)
            )
            # Move, staying on the map.
            x = min(max(x + vx[i], plane.x_min()), plane.x_max())
            y = min(max(y + vy[i], plane.y_min()), plane.y_max())
            plane.move(particles[i], x, y)
            plane.probe(particles[i])
            here = height(hills, x, y)
            total += here

            if here > best_height[i]:
                best_x[i] = x
                best_y[i] = y
                best_height[i] = here
                if here > best_height[leader]:
                    # Another particle has beaten the swarm's best: it becomes the leader.
                    plane.mark(particles[leader], "idle")
                    leader = i
                    plane.mark(particles[leader], "active")
                if i == leader:
                    plane.move(best, x, y)
        chart.add("best", iteration, best_height[leader])
        chart.add("mean", iteration, total / size)

    plane.mark(best, "path")
    return best_x[leader], best_y[leader]


def run(input: dict, t: Tracer) -> None:
    hills = input["hills"]
    plane = t.plane("landscape", input["plane"])
    plane.set_field(33, 33, lambda x, y: height(hills, x, y), relief=True)
    chart = t.plot("height", ["best", "mean"], "iteration", "height")
    particle_swarm(
        plane, chart, t, hills, input["particles"], input["iterations"], input["inertia"], input["cognitive"],
        input["social"], Prng(input["seed"]),
    )
