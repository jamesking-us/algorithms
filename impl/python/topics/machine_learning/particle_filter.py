"""Particle filter: locate a robot in a corridor by keeping many guesses, weighting them by what it senses and resampling.

The robot knows the map, where the doors are, but not where it starts. Each particle is a guess at its
position. Every step repeats three things. Move: each particle moves as the robot says it moved, plus some
random slip. Weight: the robot measures its distance to the nearest door, and each particle is weighted by
how likely that reading would be if the robot stood where the particle is. Resample: a new set of particles
is drawn from the old, each chosen with probability proportional to its weight, so unlikely guesses die out
and likely ones multiply.
"""

from algoviz import Prng, TracedPlane, Tracer, fmath


def nearest_door(doors: list[float], x: float) -> float:
    """The distance from x to the closest door."""
    best = -1.0
    for door in doors:
        d = door - x if door > x else x - door
        if best < 0.0 or d < best:
            best = d
    return best


def likelihood(doors: list[float], x: float, reading: float, noise: float) -> float:
    """How likely the reading is from position x: a bell curve around the true distance to the nearest door."""
    error = reading - nearest_door(doors, x)
    return fmath.exp(-(error * error) / (2.0 * noise * noise))


def resample(weights: list[float], prng: Prng) -> list[int]:
    """Systematic resampling: n evenly spaced pointers, one random offset, walked along the running total of weights."""
    n = len(weights)
    total = 0.0
    for w in weights:
        total += w
    step = total / n
    pointer = prng.next_double() * step
    chosen = []
    running = weights[0]
    i = 0
    for _ in range(n):
        while pointer > running and i < n - 1:
            i += 1
            running += weights[i]
        chosen.append(i)
        pointer += step
    return chosen


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Robot")
    t.legend("path", "Door")
    plane = t.plane("corridor", input["plane"])
    length = plane.x_max()
    doors = [float(d) for d in input["doors"]]
    for d in range(len(doors)):
        plane.path("door " + str(d + 1), [(doors[d], 0.0), (doors[d], plane.y_max())], False, "path")
    prng = Prng(input["seed"])
    count = input["particles"]
    noise = input["sensor_noise"]
    slip = input["motion_noise"]

    # With no idea where the robot is, the particles start spread evenly along the corridor, all equally likely.
    # A particle's height on the picture is its weight, as a fraction of the heaviest one's.
    xs = []
    weights = []
    particles = []
    for k in range(count):
        x = (k + 0.5) * length / count
        xs.append(x)
        weights.append(1.0)
        particles.append(plane.add(x, 1.0))
    robot_x = input["start"]
    robot = plane.add(robot_x, 0.0, "robot", "diamond")
    plane.mark(robot, "target")
    if not input["resample"]:
        t.note("Without resampling the particles never move to where the evidence points; only their weights change")

    for step in range(1, len(input["moves"]) + 1):
        t.set("step", step)
        # Move: the robot moves, and every particle makes the same move with its own random slip.
        move = input["moves"][step - 1]
        robot_x = robot_x + move
        plane.move(robot, robot_x, 0.0)
        for k in range(count):
            slip_k = prng.next_gaussian() * slip
            x = min(max(xs[k] + move + slip_k, 0.0), length)
            xs[k] = x
            plane.move(particles[k], x, weights[k])

        # Weight: the robot reads its distance to the nearest door, with noise, and each weight is
        # multiplied by how well its particle explains the reading.
        error = prng.next_gaussian() * noise
        reading = max(nearest_door(doors, robot_x) + error, 0.0)
        t.set("reading", reading)
        heaviest = 0.0
        for k in range(count):
            weights[k] = weights[k] * likelihood(doors, xs[k], reading, noise)
            if weights[k] > heaviest:
                heaviest = weights[k]
        if heaviest == 0.0:
            t.note("No particle explains the reading at all; the weights are reset to equal")
            heaviest = 1.0
            weights = [1.0] * count
        total = 0.0
        squares = 0.0
        estimate = 0.0
        for k in range(count):
            weights[k] = weights[k] / heaviest  # only the ratios matter; this keeps them from underflowing
            plane.move(particles[k], xs[k], weights[k])
            total += weights[k]
            squares += weights[k] * weights[k]
            estimate += weights[k] * xs[k]
        t.set("estimate", estimate / total)
        t.set("effective particles", total * total / squares)

        # Resample: draw a new generation in proportion to the weights; they all weigh the same again.
        if input["resample"]:
            chosen = resample(weights, prng)
            xs = [xs[i] for i in chosen]
            weights = [1.0] * count
            for k in range(count):
                plane.move(particles[k], xs[k], 1.0)
