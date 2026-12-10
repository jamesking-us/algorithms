"""Isolation forest: cut the plane at random until every point stands alone; the points that are cut off soonest are the anomalies.

Each tree picks a coordinate at random and a cut at random between the smallest and largest value of that
coordinate, splits the points in two, and carries on in each half. A point far from the rest is likely to be
separated by one of the first cuts; a point in a dense cluster needs many. The number of cuts it takes, the
path length, averaged over several trees and compared with what a random point of a sample this size would
need, gives the anomaly score 2^-(average / c(n)): near 1 for anomalies, near 1/2 or below for ordinary points.
"""

from algoviz import Prng, TracedGrid, TracedPlane, Tracer, fmath

EULER = 0.5772156649015329
LN2 = 0.6931471805599453


def average_path(n: int) -> float:
    """c(n): the average path length of an unsuccessful search in a binary search tree of n points."""
    if n <= 1:
        return 0.0
    harmonic = fmath.log(n - 1.0) + EULER
    return 2.0 * harmonic - 2.0 * (n - 1.0) / n


class Forest:
    def __init__(self, plane: TracedPlane, lengths: TracedGrid, points: list[int], prng: Prng, max_depth: int) -> None:
        self.plane = plane
        self.lengths = lengths
        self.points = points
        self.prng = prng
        self.max_depth = max_depth
        self.cuts = 0  # cuts drawn in the current tree

    def grow(self, tree: int, members: list[int], box: list[float], depth: int) -> None:
        """Isolate the points `members` (indices into the data) inside box = [x_lo, x_hi, y_lo, y_hi]."""
        if len(members) == 1 or depth == self.max_depth:
            self.leaf(tree, members, depth)
            return
        lo = [0.0, 0.0]
        hi = [0.0, 0.0]
        for axis in range(2):
            lo[axis] = self.coordinate(members[0], axis)
            hi[axis] = lo[axis]
            for i in members:
                value = self.coordinate(i, axis)
                lo[axis] = min(lo[axis], value)
                hi[axis] = max(hi[axis], value)
        if lo[0] == hi[0] and lo[1] == hi[1]:
            self.leaf(tree, members, depth)  # identical points: no cut can separate them
            return
        axis = self.prng.next_int(2)
        if lo[axis] == hi[axis]:
            axis = 1 - axis  # every point has the same value here: cut the other way
        cut = lo[axis] + self.prng.next_double() * (hi[axis] - lo[axis])
        self.draw(axis, cut, box)
        left = []
        right = []
        for i in members:
            if self.coordinate(i, axis) < cut:
                left.append(i)
            else:
                right.append(i)
        left_box = list(box)
        right_box = list(box)
        left_box[2 * axis + 1] = cut
        right_box[2 * axis] = cut
        if left:
            self.grow(tree, left, left_box, depth + 1)
        if right:
            self.grow(tree, right, right_box, depth + 1)

    def coordinate(self, i: int, axis: int) -> float:
        return self.plane.x(self.points[i]) if axis == 0 else self.plane.y(self.points[i])

    def draw(self, axis: int, cut: float, box: list[float]) -> None:
        """Show the cut as a segment across the box it splits."""
        self.cuts += 1
        if axis == 0:
            ends = [(cut, box[2]), (cut, box[3])]
        else:
            ends = [(box[0], cut), (box[1], cut)]
        self.plane.path(f"cut {self.cuts}", ends)

    def leaf(self, tree: int, members: list[int], depth: int) -> None:
        """The points that reached this leaf: their path length is the depth, plus c(size) if several remain."""
        length = depth + average_path(len(members))
        for i in members:
            self.plane.probe(self.points[i])
            self.lengths.set_real(i, tree, length)

    def clear(self) -> None:
        """Remove the cuts of the tree just finished."""
        for k in range(1, self.cuts + 1):
            self.plane.path(f"cut {k}", [])
        self.cuts = 0


def isolation_forest(
    plane: TracedPlane, lengths: TracedGrid, t: Tracer, points: list[int], trees: int, seed: int, max_depth: int,
    threshold: float,
) -> list[float]:
    """Grow the trees, then score every point from its average path length. Returns the scores."""
    forest = Forest(plane, lengths, points, Prng(seed), max_depth)
    n = len(points)
    whole = [plane.x_min(), plane.x_max(), plane.y_min(), plane.y_max()]
    for tree in range(trees):
        t.set("tree", tree + 1)
        if tree > 0:
            forest.clear()
        forest.grow(tree, list(range(n)), whole, 0)
    norm = average_path(n)
    t.set("c(n)", norm)
    scores = []
    for i in range(n):
        total = 0.0
        for tree in range(trees):
            total += lengths.real_value(i, tree)
        mean = total / trees
        lengths.set_real(i, trees, mean)
        score = fmath.exp(-mean / norm * LN2) if norm > 0.0 else 0.5
        lengths.set_real(i, trees + 1, score)
        scores.append(score)
        if score > threshold:
            plane.mark(points[i], "target")
            lengths.mark(i, trees + 1, "target")
    return scores


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Anomaly")
    plane = t.plane("data", input["plane"])
    names = []
    points = []
    for k, (x, y) in enumerate(input["points"]):
        names.append(chr(ord("A") + k))
        points.append(plane.add(float(x), float(y), names[k]))
    trees = input["trees"]
    columns = [f"tree {k + 1}" for k in range(trees)] + ["mean", "score"]
    lengths = t.table("path lengths", names, columns)
    isolation_forest(plane, lengths, t, points, trees, input["seed"], input["max_depth"], input["threshold"])
