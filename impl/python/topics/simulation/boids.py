"""Boids: a flock from three local rules, each boid steering by the neighbours it can see.

Separation: move away from neighbours that are too close. Alignment: match the neighbours'
average velocity. Cohesion: move towards the neighbours' average position. Every boid works out
its new velocity from the flock as it was, then all of them move at once. The box wraps around:
a boid that leaves on one side comes back on the other.
"""

import math

from algoviz import Prng, TracedPlane, TracedPlot, Tracer, fmath

TAU = 6.283185307179586


def wrapped(d: float, size: float) -> float:
    """The shorter way across a box that wraps around: a difference between -size/2 and size/2."""
    if d > size / 2.0:
        return d - size
    if d < -size / 2.0:
        return d + size
    return d


def inside(p: float, low: float, high: float) -> float:
    """A coordinate that has left the box, brought back in on the other side."""
    if p >= high:
        return p - (high - low)
    if p < low:
        return p + (high - low)
    return p


class Flock:
    def __init__(self, plane: TracedPlane, count: int, speed: float, prng: Prng) -> None:
        """`count` boids at random places, flying in random directions."""
        self.speed = speed
        self.width = plane.x_max() - plane.x_min()
        self.height = plane.y_max() - plane.y_min()
        self.x, self.y, self.vx, self.vy, self.points = [], [], [], [], []
        for _ in range(count):
            x = plane.x_min() + prng.next_double() * self.width
            y = plane.y_min() + prng.next_double() * self.height
            vx = (2.0 * prng.next_double() - 1.0) * speed
            vy = (2.0 * prng.next_double() - 1.0) * speed
            self.x.append(x)
            self.y.append(y)
            self.vx.append(vx)
            self.vy.append(vy)
            self.points.append(plane.add(x, y))

    def steer(self, i: int, sight: float, personal: float, weights: list[float]) -> tuple[float, float, list[int]]:
        """The new velocity of boid i, from the boids within `sight`. Also returns those neighbours."""
        separation, alignment, cohesion = weights
        neighbours = []
        away_x = away_y = 0.0  # pushes away from boids closer than `personal`
        toward_x = toward_y = 0.0  # the sum of the offsets to the neighbours
        heading_x = heading_y = 0.0  # the sum of the neighbours' velocities
        for j in range(len(self.x)):
            if j == i:
                continue
            dx = wrapped(self.x[j] - self.x[i], self.width)
            dy = wrapped(self.y[j] - self.y[i], self.height)
            d2 = dx * dx + dy * dy  # squared distances: no square root needed to compare them
            if d2 < sight * sight:
                neighbours.append(j)
                toward_x += dx
                toward_y += dy
                heading_x += self.vx[j]
                heading_y += self.vy[j]
                if d2 < personal * personal:
                    away_x -= dx
                    away_y -= dy
        vx = self.vx[i] + separation * away_x
        vy = self.vy[i] + separation * away_y
        if neighbours:
            count = len(neighbours)
            vx += alignment * (heading_x / count - self.vx[i]) + cohesion * (toward_x / count)
            vy += alignment * (heading_y / count - self.vy[i]) + cohesion * (toward_y / count)
        return vx, vy, neighbours

    def cruise(self, vx: float, vy: float) -> tuple[float, float]:
        """Keep the direction, at cruising speed: boids turn, but neither stop nor race."""
        speed2 = vx * vx + vy * vy
        if speed2 == 0.0:
            return vx, vy
        scale = self.speed / math.sqrt(speed2)
        return vx * scale, vy * scale

    def order(self) -> float:
        """How well the flock is aligned: the length of the summed velocities over the summed speeds, 0 to 1."""
        sum_x = sum_y = total = 0.0
        for i in range(len(self.x)):
            sum_x += self.vx[i]
            sum_y += self.vy[i]
            total += math.sqrt(self.vx[i] * self.vx[i] + self.vy[i] * self.vy[i])
        return math.sqrt(sum_x * sum_x + sum_y * sum_y) / total if total > 0.0 else 0.0


class Predator:
    """A hunter that flies straight across the box. Boids within `fear` of it flee."""

    def __init__(self, spec: dict) -> None:
        self.x, self.y = spec["at"]
        self.vx, self.vy = spec["velocity"]
        self.fear = spec["fear"]
        self.flee = spec["flee"]


def sight_circle(x: float, y: float, radius: float) -> list[tuple[float, float]]:
    """Sixteen points round a circle, to show how far a boid can see."""
    return [(x + radius * fmath.cos(TAU * k / 16), y + radius * fmath.sin(TAU * k / 16)) for k in range(16)]


def boids(plane: TracedPlane, chart: TracedPlot, t: Tracer, flock: Flock, frames: int, sight: float,
          personal: float, weights: list[float], predator: Predator | None) -> None:
    """Run the flock for `frames` frames. Boid 0 is highlighted, with the neighbours it can see."""
    plane.mark(flock.points[0], "active")
    seen: list[int] = []
    hunter = plane.add(predator.x, predator.y, label="predator", shape="diamond") if predator else -1
    plane.path("sight", sight_circle(flock.x[0], flock.y[0], sight), closed=True, state="active")
    chart.add("order", 0, flock.order())
    for frame in range(1, frames + 1):
        t.set("frame", frame)
        new_vx, new_vy = [], []
        for i in range(len(flock.x)):
            vx, vy, neighbours = flock.steer(i, sight, personal, weights)
            if predator:
                dx = wrapped(predator.x - flock.x[i], flock.width)
                dy = wrapped(predator.y - flock.y[i], flock.height)
                if dx * dx + dy * dy < predator.fear * predator.fear:
                    vx -= predator.flee * dx  # flee: steer straight away from the predator
                    vy -= predator.flee * dy
            vx, vy = flock.cruise(vx, vy)
            new_vx.append(vx)
            new_vy.append(vy)
            if i == 0 and (seen or neighbours):
                plane.mark_all(seen, "idle")
                seen = [flock.points[j] for j in neighbours]
                plane.mark_all(seen, "frontier")
        # Every boid has decided; now they all move.
        for i in range(len(flock.x)):
            flock.vx[i] = new_vx[i]
            flock.vy[i] = new_vy[i]
            flock.x[i] = inside(flock.x[i] + flock.vx[i], plane.x_min(), plane.x_max())
            flock.y[i] = inside(flock.y[i] + flock.vy[i], plane.y_min(), plane.y_max())
            plane.move(flock.points[i], flock.x[i], flock.y[i])
        plane.path("sight", sight_circle(flock.x[0], flock.y[0], sight), closed=True, state="active")
        if predator:
            predator.x = inside(predator.x + predator.vx, plane.x_min(), plane.x_max())
            predator.y = inside(predator.y + predator.vy, plane.y_min(), plane.y_max())
            plane.move(hunter, predator.x, predator.y)
        chart.add("order", frame, flock.order())


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("box", input["plane"])
    chart = t.plot("alignment", ["order"], "frame", "order, 0 to 1")
    flock = Flock(plane, input["boids"], input["speed"], Prng(input["seed"]))
    weights = [input["separation"], input["alignment"], input["cohesion"]]
    predator = Predator(input["predator"]) if "predator" in input else None
    boids(plane, chart, t, flock, input["frames"], input["sight"], input["personal"], weights, predator)
