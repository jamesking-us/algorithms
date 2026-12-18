"""Contrastive learning: pull the two views of each item together and push every other item away.

Every view has an embedding, a point on the unit circle, and the similarity of two views is the dot
product of their embeddings. For each view the loss is a softmax over all the other views, at a
temperature, that wants the partner view to win (InfoNCE). Gradient descent moves the points along the
circle. Here each embedding is its own free parameter; a real system trains a network that produces them.
"""

from algoviz import Prng, TracedPlane, TracedPlot, Tracer, fmath


def square_root(x: float) -> float:
    """Newton's method for the square root, written out so every language rounds the same way."""
    if x <= 0.0:
        return 0.0
    guess = x if x > 1.0 else 1.0
    for _ in range(60):
        guess = 0.5 * (guess + x / guess)
    return guess


def onto_circle(v: list[float]) -> list[float]:
    """The unit vector in the direction of v."""
    length = square_root(v[0] * v[0] + v[1] * v[1])
    return [v[0] / length, v[1] / length]


def similarity(a: list[float], b: list[float]) -> float:
    """The dot product of two unit vectors: the cosine of the angle between them."""
    return a[0] * b[0] + a[1] * b[1]


def partner(view: int) -> int:
    """Views 2k and 2k+1 are the two views of item k."""
    return view + 1 if view % 2 == 0 else view - 1


def attention(u: list[list[float]], i: int, temperature: float) -> list[float]:
    """The softmax over every view but i itself of similarity / temperature: how hard i looks at each."""
    scores = [similarity(u[i], u[k]) / temperature for k in range(len(u))]
    top = scores[partner(i)]
    for k in range(len(u)):
        if k != i and scores[k] > top:
            top = scores[k]
    weights = [0.0 if k == i else fmath.exp(scores[k] - top) for k in range(len(u))]
    total = 0.0
    for k in range(len(u)):
        total += weights[k]
    return [w / total for w in weights]


def loss(u: list[list[float]], temperature: float, push: bool) -> float:
    """The mean over views of -log(share of the softmax the partner gets); without the push, just -similarity / T."""
    total = 0.0
    for i in range(len(u)):
        if push:
            total -= fmath.log(attention(u, i, temperature)[partner(i)])
        else:
            total -= similarity(u[i], u[partner(i)]) / temperature
    return total / len(u)


def slopes(u: list[list[float]], temperature: float, push: bool) -> list[list[float]]:
    """The slope of the loss with respect to each embedding.

    The loss of view i changes with the similarity s(i, k) at the rate (p(i, k) - [k is i's partner]) / T:
    negative for the partner (raise that similarity), positive for everyone else (lower it).
    """
    n = len(u)
    result = [[0.0, 0.0] for _ in range(n)]
    for i in range(n):
        p = attention(u, i, temperature) if push else [0.0] * n
        for k in range(n):
            if k == i:
                continue
            rate = (p[k] - (1.0 if k == partner(i) else 0.0)) / (temperature * n)
            # s(i, k) = u[i] · u[k] depends on both ends.
            result[i][0] += rate * u[k][0]
            result[i][1] += rate * u[k][1]
            result[k][0] += rate * u[i][0]
            result[k][1] += rate * u[i][1]
    return result


def step(u: list[list[float]], temperature: float, push: bool, rate: float) -> None:
    """One step of gradient descent, then every embedding is put back on the circle."""
    g = slopes(u, temperature, push)
    for i in range(len(u)):
        u[i] = onto_circle([u[i][0] - rate * g[i][0], u[i][1] - rate * g[i][1]])


def own_pair(u: list[list[float]]) -> float:
    """The mean similarity of a view and its partner: 1 when every pair has met."""
    total = 0.0
    for i in range(len(u)):
        total += similarity(u[i], u[partner(i)])
    return total / len(u)


def nearest_other(u: list[list[float]]) -> float:
    """The mean, over views, of the similarity to the closest view of a different item."""
    total = 0.0
    for i in range(len(u)):
        best = -1.0
        for k in range(len(u)):
            if k != i and k != partner(i):
                best = max(best, similarity(u[i], u[k]))
        total += best
    return total / len(u)


def circle(segments: int) -> list[tuple[float, float]]:
    """Points around the unit circle, for the picture only."""
    points = []
    for k in range(segments):
        angle = 2.0 * fmath.PI * k / segments
        points.append((fmath.cos(angle), fmath.sin(angle)))
    return points


def run(input: dict, t: Tracer) -> None:
    names = input["items"]
    temperature = input["temperature"]
    push = input["push"]
    prng = Prng(input["seed"])
    # An untrained start: every embedding is the same direction plus a little noise.
    u = []
    for _ in range(2 * len(names)):
        dx = prng.next_gaussian() * input["start_spread"]
        dy = prng.next_gaussian() * input["start_spread"]
        u.append(onto_circle([1.0 + dx, dy]))

    plane = t.plane("embeddings", input["plane"])
    plane.path("unit circle", circle(48), True)
    points = []
    for i in range(len(u)):
        point = plane.add(u[i][0], u[i][1], names[i // 2] + str(i % 2 + 1))
        plane.group(point, i // 2)
        points.append(point)
    chart = t.plot("similarity", ["own pair", "nearest other item"], "epoch", "similarity")
    loss_chart = t.plot("loss", ["loss"], "epoch", "loss")
    t.set("temperature", temperature)
    t.set("epoch", 0)
    chart.add("own pair", 0, own_pair(u))
    chart.add("nearest other item", 0, nearest_other(u))
    loss_chart.add("loss", 0, loss(u, temperature, push))
    if not push:
        t.note("The push-apart term is switched off: only the pull between the two views of an item is left")

    epochs = input["epochs"]
    every = input["every"]
    for epoch in range(1, epochs + 1):
        step(u, temperature, push, input["rate"])
        if epoch % every == 0 or epoch == epochs:
            t.set("epoch", epoch)
            for i in range(len(u)):
                plane.move(points[i], u[i][0], u[i][1])
            chart.add("own pair", epoch, own_pair(u))
            chart.add("nearest other item", epoch, nearest_other(u))
            loss_chart.add("loss", epoch, loss(u, temperature, push))

    pair = own_pair(u)
    other = nearest_other(u)
    t.set("own pair", pair)
    t.set("nearest other item", other)
    # With the items spread evenly round the circle, neighbours would be this similar and no more.
    even = fmath.cos(2.0 * fmath.PI / len(names))
    if other > 0.9:
        t.note("Other items are as close as the partner: the embedding cannot tell items apart")
    elif pair > 0.9 and other > even + 0.15:
        t.note("Each pair has met, but the items are still crowded together, not spread evenly round the circle: the push apart has been weak")
    elif pair > 0.9:
        t.note("Each pair has met and the items stand apart: similarity now means same item")
    else:
        t.note("The pairs have not met yet")
