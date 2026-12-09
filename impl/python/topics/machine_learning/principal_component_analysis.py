"""Principal component analysis: find the direction along which the data varies most, and measure every point along it."""

import math

from algoviz import TracedPlane, Tracer


def centre(plane: TracedPlane, points: list[int]) -> None:
    """Move the data so that its mean sits at the origin: PCA is about spread, not position."""
    sum_x = 0.0
    sum_y = 0.0
    for p in points:
        sum_x += plane.x(p)
        sum_y += plane.y(p)
    mean_x = sum_x / len(points)
    mean_y = sum_y / len(points)
    mean = plane.add(mean_x, mean_y, "mean", "diamond")
    for p in points:
        plane.move(p, plane.x(p) - mean_x, plane.y(p) - mean_y)
    plane.move(mean, 0.0, 0.0)


def covariance(plane: TracedPlane, points: list[int]) -> tuple[float, float, float]:
    """The covariance matrix [[xx, xy], [xy, yy]] of centred data, as its three different entries."""
    xx = 0.0
    xy = 0.0
    yy = 0.0
    for p in points:
        xx += plane.x(p) * plane.x(p)
        xy += plane.x(p) * plane.y(p)
        yy += plane.y(p) * plane.y(p)
    divisor = max(len(points) - 1, 1)
    return xx / divisor, xy / divisor, yy / divisor


def variance_along(xx: float, xy: float, yy: float, vx: float, vy: float) -> float:
    """The variance of the data measured along the unit vector v: v · (C v)."""
    return vx * (xx * vx + xy * vy) + vy * (xy * vx + yy * vy)


def line_through_origin(plane: TracedPlane, vx: float, vy: float) -> list[tuple[float, float]]:
    """Two ends of the line through the origin along (vx, vy), far enough apart to cross the whole plane."""
    reach = (plane.x_max() - plane.x_min()) + (plane.y_max() - plane.y_min())
    return [(-reach * vx, -reach * vy), (reach * vx, reach * vy)]


def first_component(
    plane: TracedPlane, t: Tracer, xx: float, xy: float, yy: float, start_x: float, start_y: float,
    max_iterations: int, tolerance: float,
) -> tuple[float, float]:
    """Power iteration: multiply a vector by the matrix and rescale it to length 1, until it stops turning.

    Each multiplication stretches the vector most along the direction of greatest variance, so
    that direction takes over. Returns the unit vector it settles on.
    """
    length = math.sqrt(start_x * start_x + start_y * start_y)
    vx = start_x / length
    vy = start_y / length
    plane.path("direction", line_through_origin(plane, vx, vy))
    t.set("variance along it", variance_along(xx, xy, yy, vx, vy))
    for iteration in range(1, max_iterations + 1):
        wx = xx * vx + xy * vy
        wy = xy * vx + yy * vy
        length = math.sqrt(wx * wx + wy * wy)
        if length == 0.0:
            break  # no variance in this direction at all: nothing to follow
        wx /= length
        wy /= length
        turned = (wx - vx) * (wx - vx) + (wy - vy) * (wy - vy)
        vx = wx
        vy = wy
        t.set("iteration", iteration)
        plane.path("direction", line_through_origin(plane, vx, vy))
        t.set("variance along it", variance_along(xx, xy, yy, vx, vy))
        if turned < tolerance * tolerance:
            break
    return vx, vy


def project(plane: TracedPlane, points: list[int], vx: float, vy: float) -> list[float]:
    """Replace each point by the nearest point of the line: one coordinate along v instead of two."""
    scores = []
    for p in points:
        along = plane.x(p) * vx + plane.y(p) * vy
        plane.move(p, along * vx, along * vy)
        scores.append(along)
    return scores


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("data", input["plane"])
    points = [plane.add(float(x), float(y)) for x, y in input["points"]]
    centre(plane, points)
    xx, xy, yy = covariance(plane, points)
    t.set("variance of x", xx)
    t.set("variance of y", yy)
    t.set("covariance", xy)
    vx, vy = first_component(
        plane, t, xx, xy, yy, float(input["start"][0]), float(input["start"][1]), input["max_iterations"], input["tolerance"]
    )
    project(plane, points, vx, vy)
    if xx + yy > 0.0:
        t.set("share of variance kept", variance_along(xx, xy, yy, vx, vy) / (xx + yy))
