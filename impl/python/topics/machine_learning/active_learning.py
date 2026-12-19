"""Active learning: let the model choose which points to have labelled, one at a time.

A pool of points starts unlabelled except for one point of each class. Each round a logistic regression is fitted
to the labelled points and asks for one more label. Uncertainty sampling asks for the unlabelled point the model is
least sure about: the one nearest its boundary. Random sampling, run alongside on the same pool, asks for any
unlabelled point. Labels come from the pool's hidden classes: the stand-in for a person answering.
"""

from algoviz import Prng, TracedPlane, Tracer, fmath


def make_pool(prng: Prng, clusters: list[dict]) -> tuple[list[float], list[float], list[int]]:
    """Points scattered around each cluster's centre, each with its cluster's class."""
    xs = []
    ys = []
    labels = []
    for cluster in clusters:
        for _ in range(cluster["count"]):
            dx = prng.next_gaussian()
            dy = prng.next_gaussian()
            xs.append(cluster["x"] + cluster["spread"] * dx)
            ys.append(cluster["y"] + cluster["spread"] * dy)
            labels.append(cluster["label"])
    return xs, ys, labels


def fit(xs: list[float], ys: list[float], labels: list[int], chosen: list[int], steps: int, rate: float,
        penalty: float) -> list[float]:
    """Logistic regression by gradient descent from zero: [bias, weight on x, weight on y]. A small penalty on the
    two weights keeps them finite when the labelled points can be split perfectly."""
    w = [0.0, 0.0, 0.0]
    for _ in range(steps):
        slope = [0.0, 0.0, 0.0]
        for k in chosen:
            error = fmath.sigmoid(w[0] + w[1] * xs[k] + w[2] * ys[k]) - labels[k]
            slope[0] += error
            slope[1] += error * xs[k]
            slope[2] += error * ys[k]
        w[0] -= rate * slope[0] / len(chosen)
        w[1] -= rate * (slope[1] / len(chosen) + penalty * w[1])
        w[2] -= rate * (slope[2] / len(chosen) + penalty * w[2])
    return w


def accuracy(w: list[float], xs: list[float], ys: list[float], labels: list[int]) -> int:
    """The percentage of the whole pool the model classifies correctly."""
    right = 0
    for k in range(len(xs)):
        if (w[0] + w[1] * xs[k] + w[2] * ys[k] >= 0.0) == (labels[k] == 1):
            right += 1
    return 100 * right // len(xs)


def boundary(w: list[float], plane: TracedPlane) -> list[tuple[float, float]]:
    """Where the line bias + a·x + b·y = 0 crosses the edges of the plane: the first two crossings found."""
    ends = []
    if w[2] != 0.0:
        for x in [plane.x_min(), plane.x_max()]:
            y = -(w[0] + w[1] * x) / w[2]
            if plane.y_min() <= y <= plane.y_max():
                ends.append((x, y))
    if w[1] != 0.0:
        for y in [plane.y_min(), plane.y_max()]:
            x = -(w[0] + w[2] * y) / w[1]
            if plane.x_min() < x < plane.x_max():
                ends.append((x, y))
    return ends[:2]


def most_uncertain(w: list[float], xs: list[float], ys: list[float], labelled: list[bool]) -> int:
    """The unlabelled point closest to the boundary: the smallest |bias + a·x + b·y| (the first on a tie)."""
    best = -1
    best_margin = 0.0
    for k in range(len(xs)):
        if labelled[k]:
            continue
        margin = w[0] + w[1] * xs[k] + w[2] * ys[k]
        margin = margin if margin >= 0.0 else -margin
        if best < 0 or margin < best_margin:
            best = k
            best_margin = margin
    return best


def any_unlabelled(prng: Prng, labelled: list[bool]) -> int:
    """An unlabelled point chosen at random."""
    left = [k for k in range(len(labelled)) if not labelled[k]]
    return left[prng.next_int(len(left))]


def run(input: dict, t: Tracer) -> None:
    prng = Prng(input["seed"])
    xs, ys, labels = make_pool(prng, input["clusters"])
    steps = input["steps"]
    rate = input["rate"]
    penalty = input["penalty"]
    t.legend("done", "Asked by uncertainty sampling")
    t.legend("frontier", "Asked by random sampling")

    plane = t.plane("pool", input["plane"])
    for k in range(len(xs)):
        plane.add(xs[k], ys[k])
    chart = t.plot("accuracy on the pool", ["uncertainty", "random"], "labels", "accuracy %", y_range=(0, 100))
    everything = fit(xs, ys, labels, list(range(len(xs))), steps, rate, penalty)
    chart.reference("every label", accuracy(everything, xs, ys, labels))

    # Both strategies start from the same two labels: the first point of each class.
    best = accuracy(everything, xs, ys, labels)
    first = [labels.index(0), labels.index(1)]
    asked = [list(first), list(first)]
    labelled = [[False] * len(xs), [False] * len(xs)]
    for k in first:
        labelled[0][k] = True
        labelled[1][k] = True
        plane.group(k, labels[k])
        plane.mark(k, "done")
    names = ["uncertainty", "random"]
    reached = [0, 0]  # how many labels each strategy needed to come within 2 points of the every-label model
    t.note("One labelled point of each class to start. Each round both strategies fit a logistic regression and ask for one more label")
    for round_number in range(input["queries"] + 1):
        for s in range(2):
            w = fit(xs, ys, labels, asked[s], steps, rate, penalty)
            plane.path(f"{names[s]} boundary", boundary(w, plane), False, "path" if s == 0 else "frontier")
            score = accuracy(w, xs, ys, labels)
            chart.add(names[s], len(asked[s]), score)
            if reached[s] == 0 and score >= best - 2:
                reached[s] = len(asked[s])
            if round_number == input["queries"]:
                continue
            k = most_uncertain(w, xs, ys, labelled[s]) if s == 0 else any_unlabelled(prng, labelled[s])
            labelled[s][k] = True
            asked[s].append(k)
            plane.group(k, labels[k])
            if s == 0 or not labelled[0][k]:
                plane.mark(k, "done" if s == 0 else "frontier")
        t.set("labels", len(asked[0]))

    if reached[0] > 0 and reached[1] > 0:
        t.note(f"Within 2 points of the model given every label ({best}%): uncertainty sampling after {reached[0]} labels, random sampling after {reached[1]}")
    elif reached[1] > 0:
        t.note(f"Random sampling comes within 2 points of the model given every label ({best}%) after {reached[1]} labels; uncertainty sampling never does. Asking only near its own boundary, it never learns what it does not know")
    elif reached[0] > 0:
        t.note(f"Uncertainty sampling comes within 2 points of the model given every label ({best}%) after {reached[0]} labels; random sampling never does")
    else:
        t.note(f"Neither strategy comes within 2 points of the model given every label ({best}%) in {len(asked[0])} labels")
