"""Linear discriminant analysis: the direction that best separates two classes, and a threshold on it.

Fisher's idea: project the points onto a line so that the two class means land far apart while each class
stays tightly packed. That direction is w = S_w^-1 (mean B - mean A), where S_w, the within-class scatter,
adds up how each class spreads around its own mean. A point is put in class B when its projection lies past
the midpoint of the two projected means. Principal component analysis, which ignores the classes, is drawn
for comparison: it follows the spread of all the points, which need not separate them at all.
"""

import math

from algoviz import TracedGrid, TracedPlane, Tracer

NAMES = ["A", "B"]


def class_mean(plane: TracedPlane, points: list[int], labels: list[int], k: int) -> tuple[float, float]:
    """The mean of the points of class k."""
    sum_x = 0.0
    sum_y = 0.0
    count = 0
    for i in range(len(points)):
        if labels[i] == k:
            sum_x += plane.x(points[i])
            sum_y += plane.y(points[i])
            count += 1
    return sum_x / count, sum_y / count


def within_scatter(
    plane: TracedPlane, scatter: TracedGrid, points: list[int], labels: list[int], means: list[tuple[float, float]]
) -> tuple[float, float, float]:
    """S_w: for every point, the outer product of its offset from its own class mean, summed.

    It is symmetric, [[xx, xy], [xy, yy]], so three numbers describe it.
    """
    xx = 0.0
    xy = 0.0
    yy = 0.0
    for i in range(len(points)):
        mean_x, mean_y = means[labels[i]]
        dx = plane.x(points[i]) - mean_x
        dy = plane.y(points[i]) - mean_y
        xx += dx * dx
        xy += dx * dy
        yy += dy * dy
    scatter.set_real(0, 0, xx)
    scatter.set_real(0, 1, xy)
    scatter.set_real(1, 0, xy)
    scatter.set_real(1, 1, yy)
    return xx, xy, yy


def fisher_direction(xx: float, xy: float, yy: float, dx: float, dy: float) -> tuple[float, float]:
    """w = S_w^-1 d for the difference d of the means, scaled to length 1.

    The inverse of [[a, b], [b, c]] is [[c, -b], [-b, a]] / (a c - b^2). If S_w cannot be inverted (every
    class lies on a line), the difference of the means itself is used.
    """
    det = xx * yy - xy * xy
    if det > 0.0:
        wx = (yy * dx - xy * dy) / det
        wy = (xx * dy - xy * dx) / det
    else:
        wx = dx
        wy = dy
    length = math.sqrt(wx * wx + wy * wy)
    if length == 0.0:
        return 1.0, 0.0
    return wx / length, wy / length


def principal_direction(plane: TracedPlane, points: list[int]) -> tuple[float, float]:
    """The direction of greatest spread of all the points together, ignoring the classes.

    For the covariance [[a, b], [b, c]] the largest eigenvalue is m + sqrt(((a - c) / 2)^2 + b^2) with
    m = (a + c) / 2, and (b, lambda - a) or (lambda - c, b) points along it.
    """
    sum_x = 0.0
    sum_y = 0.0
    for p in points:
        sum_x += plane.x(p)
        sum_y += plane.y(p)
    mean_x = sum_x / len(points)
    mean_y = sum_y / len(points)
    a = 0.0
    b = 0.0
    c = 0.0
    for p in points:
        dx = plane.x(p) - mean_x
        dy = plane.y(p) - mean_y
        a += dx * dx
        b += dx * dy
        c += dy * dy
    half = (a - c) / 2.0
    largest = (a + c) / 2.0 + math.sqrt(half * half + b * b)
    if a >= c:
        vx = largest - c
        vy = b
    else:
        vx = b
        vy = largest - a
    length = math.sqrt(vx * vx + vy * vy)
    if length == 0.0:
        return 1.0, 0.0
    return vx / length, vy / length


def line_along(plane: TracedPlane, cx: float, cy: float, vx: float, vy: float) -> list[tuple[float, float]]:
    """Two ends of the line through (cx, cy) along (vx, vy), far enough apart to cross the whole plane."""
    reach = (plane.x_max() - plane.x_min()) + (plane.y_max() - plane.y_min())
    return [(cx - reach * vx, cy - reach * vy), (cx + reach * vx, cy + reach * vy)]


def misclassified(
    plane: TracedPlane, points: list[int], labels: list[int], means: list[tuple[float, float]], vx: float, vy: float
) -> list[int]:
    """Put each point in class B when its projection lies past the midpoint of the projected means.

    Returns the points that land in the wrong class.
    """
    threshold = ((means[0][0] + means[1][0]) / 2.0) * vx + ((means[0][1] + means[1][1]) / 2.0) * vy
    b_high = (means[1][0] - means[0][0]) * vx + (means[1][1] - means[0][1]) * vy >= 0.0  # which side is B?
    wrong = []
    for i in range(len(points)):
        along = plane.x(points[i]) * vx + plane.y(points[i]) * vy
        guess = 1 if (along > threshold) == b_high else 0
        if guess != labels[i]:
            wrong.append(points[i])
    return wrong


def project(plane: TracedPlane, points: list[int], cx: float, cy: float, vx: float, vy: float) -> None:
    """Move every point to the nearest point of the line through (cx, cy) along v: one number instead of two."""
    for p in points:
        along = (plane.x(p) - cx) * vx + (plane.y(p) - cy) * vy
        plane.move(p, cx + along * vx, cy + along * vy)


def lda(plane: TracedPlane, scatter: TracedGrid, t: Tracer, points: list[int], labels: list[int]) -> tuple[float, float]:
    """Find the discriminant direction and its decision boundary, compare it with PCA's, and project onto it."""
    means = [class_mean(plane, points, labels, 0), class_mean(plane, points, labels, 1)]
    for k in range(2):
        centre = plane.add(means[k][0], means[k][1], f"mean {NAMES[k]}", "diamond")
        plane.group(centre, k)
    xx, xy, yy = within_scatter(plane, scatter, points, labels, means)

    wx, wy = fisher_direction(xx, xy, yy, means[1][0] - means[0][0], means[1][1] - means[0][1])
    mid_x = (means[0][0] + means[1][0]) / 2.0
    mid_y = (means[0][1] + means[1][1]) / 2.0
    plane.path("LDA direction", line_along(plane, mid_x, mid_y, wx, wy), False, "path")
    t.set("threshold", mid_x * wx + mid_y * wy)
    # The boundary is the line through the midpoint at right angles to w: one side is A, the other B.
    plane.path("boundary", line_along(plane, mid_x, mid_y, -wy, wx), False, "done")
    wrong = misclassified(plane, points, labels, means, wx, wy)
    if wrong:
        plane.mark_all(wrong, "rejected")
    t.set("errors along LDA", len(wrong))

    px, py = principal_direction(plane, points)
    plane.path("PCA direction", line_along(plane, mid_x, mid_y, px, py), False, "visited")
    t.set("errors along PCA", len(misclassified(plane, points, labels, means, px, py)))

    project(plane, points, mid_x, mid_y, wx, wy)
    return wx, wy


def run(input: dict, t: Tracer) -> None:
    t.legend("path", "LDA direction")
    t.legend("done", "Boundary")
    t.legend("visited", "PCA direction")
    t.legend("rejected", "Misclassified")
    plane = t.plane("data", input["plane"])
    points = []
    labels = []
    for k in range(2):
        for x, y in input["classes"][k]:
            p = plane.add(float(x), float(y))
            plane.group(p, k)
            points.append(p)
            labels.append(k)
    scatter = t.table("within-class scatter", ["x", "y"], ["x", "y"])
    lda(plane, scatter, t, points, labels)
