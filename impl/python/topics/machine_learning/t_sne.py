"""t-SNE: lay out high-dimensional points on a plane so that each point keeps roughly the same near neighbours.

First, for every pair of points, an affinity p_ij says how strongly they are neighbours in the original
space: a bell curve around each point, its width chosen so that every point has about `perplexity`
effective neighbours. Then the points start at random on the plane, where the affinity q_ij is measured
with a heavy-tailed curve, 1 / (1 + distance^2). Gradient descent moves the points to make q match p:
pairs with p > q attract, pairs with p < q repel. The heavy tail lets far-apart clusters drift well apart.
"""

from algoviz import Prng, TracedGrid, TracedPlane, TracedPlot, Tracer, fmath


def squared_distances(data: list[list[float]]) -> list[list[float]]:
    n = len(data)
    result = [[0.0] * n for _ in range(n)]
    for i in range(n):
        for j in range(n):
            total = 0.0
            for d in range(len(data[i])):
                diff = data[i][d] - data[j][d]
                total += diff * diff
            result[i][j] = total
    return result


def conditional_row(distances: list[float], i: int, beta: float) -> tuple[list[float], float]:
    """p_j|i proportional to exp(-beta * d_ij^2), and the entropy of that distribution in nats.

    Distances are counted from the nearest neighbour's. That changes no probability, but the nearest term is
    exp(0) = 1, so the sum cannot underflow to 0 however narrow the bell.
    """
    nearest = -1.0
    for j in range(len(distances)):
        if j != i and (nearest < 0.0 or distances[j] < nearest):
            nearest = distances[j]
    row = []
    total = 0.0
    for j in range(len(distances)):
        value = 0.0 if j == i else fmath.exp(-beta * (distances[j] - nearest))
        row.append(value)
        total += value
    if total == 0.0:
        return row, 0.0  # a point with no neighbours at all
    weighted = 0.0
    for j in range(len(distances)):
        row[j] = row[j] / total
        weighted += (distances[j] - nearest) * row[j]
    return row, fmath.log(total) + beta * weighted


def calibrate(distances: list[float], i: int, perplexity: float) -> list[float]:
    """Find, by bisection, the width (as beta = 1 / 2 sigma^2) that gives point i the wanted perplexity."""
    target = fmath.log(perplexity)  # perplexity 2^H in bits is e^H in nats
    beta = 1.0
    low = 0.0
    high = -1.0  # no upper bound found yet
    row, entropy = conditional_row(distances, i, beta)
    for _ in range(50):
        if entropy - target < 1e-5 and target - entropy < 1e-5:
            break
        if entropy > target:
            low = beta  # too many neighbours: narrow the bell
            beta = beta * 2.0 if high < 0.0 else (beta + high) / 2.0
        else:
            high = beta  # too few: widen it
            beta = (beta + low) / 2.0
        row, entropy = conditional_row(distances, i, beta)
    return row


def affinities(data: list[list[float]], perplexity: float, table: TracedGrid) -> list[list[float]]:
    """The symmetric affinities p_ij = (p_j|i + p_i|j) / 2n, which sum to 1 over all pairs."""
    n = len(data)
    distances = squared_distances(data)
    conditional = [calibrate(distances[i], i, perplexity) for i in range(n)]
    p = [[0.0] * n for _ in range(n)]
    for i in range(n):
        for j in range(n):
            p[i][j] = (conditional[i][j] + conditional[j][i]) / (2.0 * n)
            table.set_real(i, j, p[i][j])
    return p


def low_affinities(plane: TracedPlane, points: list[int]) -> tuple[list[list[float]], float]:
    """The unnormalised 1 / (1 + d^2) for every pair on the plane, and their sum."""
    n = len(points)
    kernel = [[0.0] * n for _ in range(n)]
    total = 0.0
    for i in range(n):
        for j in range(n):
            if i != j:
                dx = plane.x(points[i]) - plane.x(points[j])
                dy = plane.y(points[i]) - plane.y(points[j])
                kernel[i][j] = 1.0 / (1.0 + dx * dx + dy * dy)
                total += kernel[i][j]
    return kernel, total


def divergence(p: list[list[float]], kernel: list[list[float]], total: float) -> float:
    """KL(P || Q) = sum of p_ij * log(p_ij / q_ij): what the layout loses about the neighbourhoods."""
    result = 0.0
    for i in range(len(p)):
        for j in range(len(p)):
            if i != j and p[i][j] > 0.0:
                result += p[i][j] * fmath.log(p[i][j] * total / kernel[i][j])
    return result


def step(p: list[list[float]], plane: TracedPlane, points: list[int], velocity: list[list[float]],
         rate: float, momentum: float, exaggeration: float) -> float:
    """One step of gradient descent with momentum. Returns the divergence before the step."""
    n = len(points)
    kernel, total = low_affinities(plane, points)
    loss = divergence(p, kernel, total)
    gradients = []
    for i in range(n):
        gx = 0.0
        gy = 0.0
        for j in range(n):
            if i != j:
                # 4 (p_ij - q_ij) / (1 + d^2) along y_i - y_j: positive pulls i towards j.
                strength = 4.0 * (exaggeration * p[i][j] - kernel[i][j] / total) * kernel[i][j]
                gx += strength * (plane.x(points[i]) - plane.x(points[j]))
                gy += strength * (plane.y(points[i]) - plane.y(points[j]))
        gradients.append((gx, gy))
    for i in range(n):
        velocity[i][0] = momentum * velocity[i][0] - rate * gradients[i][0]
        velocity[i][1] = momentum * velocity[i][1] - rate * gradients[i][1]
        plane.move(points[i], plane.x(points[i]) + velocity[i][0], plane.y(points[i]) + velocity[i][1])
    return loss


def run(input: dict, t: Tracer) -> None:
    data = input["data"]
    names = input["names"]
    n = len(data)
    table = t.table("affinity", names, names)
    p = affinities(data, input["perplexity"], table)

    plane = t.plane("layout", input["plane"])
    prng = Prng(input["seed"])
    points = []
    for i in range(n):
        x = prng.next_gaussian() * 0.1
        y = prng.next_gaussian() * 0.1
        point = plane.add(x, y, names[i])
        plane.group(point, input["groups"][i])
        points.append(point)
    chart = t.plot("divergence", ["KL divergence"], "iteration", "KL(P || Q)")

    velocity = [[0.0, 0.0] for _ in range(n)]
    iterations = input["iterations"]
    every = input["every"]
    early = input["early"]
    t.set("exaggeration", input["exaggeration"])
    t.pause()  # the layout is redrawn only every few iterations
    for k in range(1, iterations + 1):
        exaggeration = input["exaggeration"] if k <= early else 1.0
        if k == early + 1:
            t.resume()
            t.set("exaggeration", 1.0)
            t.note("Early exaggeration ends: the affinities p are no longer multiplied")
            t.pause()
        loss = step(p, plane, points, velocity, input["rate"], input["momentum"], exaggeration)
        if k % every == 0 or k == iterations:
            t.resume()
            t.set("iteration", k)
            for i in range(n):
                plane.move(points[i], plane.x(points[i]), plane.y(points[i]))
            chart.add("KL divergence", k, loss)
            t.pause()
    t.resume()
