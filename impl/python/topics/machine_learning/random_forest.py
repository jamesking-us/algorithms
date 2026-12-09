"""Random forest: grow several small decision trees, each on its own resample of the data and its own random features, and let them vote."""

import math
from dataclasses import dataclass

from algoviz import Prng, TracedNode, TracedNodes, TracedPlane, Tracer

AXES = ["x", "y"]


@dataclass
class Rule:
    """What one node of a tree does: the test `axis < threshold`, or in a leaf (axis -1) only a prediction."""

    axis: int
    threshold: float
    prediction: int


@dataclass
class Box:
    """The part of the plane that reaches a node."""

    x_low: float
    x_high: float
    y_low: float
    y_high: float


def gini(counts: list[int]) -> float:
    """Gini impurity: the chance that two points drawn at random from the node are of different classes."""
    total = sum(counts)
    impurity = 1.0
    for count in counts:
        share = count / total
        impurity -= share * share
    return impurity


def majority(counts: list[int]) -> int:
    """The class with the most votes or points; the earliest of several equally common."""
    best = 0
    for c in range(len(counts)):
        if counts[c] > counts[best]:
            best = c
    return best


def decimal(value: float) -> str:
    """The number to two decimal places without trailing zeros, written the same way in every language."""
    hundredths = math.floor(abs(value) * 100.0 + 0.5)
    text = str(hundredths // 100)
    if hundredths % 100 != 0:
        text += "." + str(hundredths % 100 // 10)
        if hundredths % 10 != 0:
            text += str(hundredths % 10)
    return "-" + text if value < 0.0 and hundredths > 0 else text


def boundary(axis: int, threshold: float, box: Box) -> list[tuple[float, float]]:
    """The two ends of the line `axis = threshold` where it crosses the box."""
    if axis == 0:
        return [(threshold, box.y_low), (threshold, box.y_high)]
    return [(box.x_low, threshold), (box.x_high, threshold)]


def outline(box: Box) -> list[tuple[float, float]]:
    return [(box.x_low, box.y_low), (box.x_high, box.y_low), (box.x_high, box.y_high), (box.x_low, box.y_high)]


class Forest:
    """Classification trees over points of the plane, each grown on a bootstrap sample with one random feature per split."""

    def __init__(self, plane: TracedPlane, nodes: TracedNodes, t: Tracer, points: list[int], labels: list[int], max_depth: int, prng: Prng) -> None:
        self.plane = plane
        self.nodes = nodes
        self.t = t
        self.points = points
        self.labels = labels
        self.classes = max(labels) + 1
        self.max_depth = max_depth
        self.prng = prng
        self.rules: list[Rule] = []  # indexed by node id
        self.roots: list[TracedNode] = []
        self.lines: list[str] = []  # the split lines of the tree being grown

    def coordinate(self, i: int, axis: int) -> float:
        return self.plane.x(self.points[i]) if axis == 0 else self.plane.y(self.points[i])

    def counts(self, members: list[int]) -> list[int]:
        """How many of the points belong to each class, counting a point drawn twice twice."""
        counts = [0] * self.classes
        for i in members:
            counts[self.labels[i]] += 1
        return counts

    def best_threshold(self, members: list[int], axis: int) -> float | None:
        """The threshold on one axis, halfway between two neighbouring values, that leaves the purest two sides.

        Of equally good thresholds the lowest wins. None if every point has the same value on this axis.
        """
        values = sorted({self.coordinate(i, axis) for i in members})
        best = None
        best_impurity = 0.0
        for k in range(len(values) - 1):
            threshold = (values[k] + values[k + 1]) / 2.0
            below = self.counts([i for i in members if self.coordinate(i, axis) < threshold])
            above = self.counts([i for i in members if self.coordinate(i, axis) >= threshold])
            impurity = (sum(below) * gini(below) + sum(above) * gini(above)) / len(members)
            if best is None or impurity < best_impurity:
                best = threshold
                best_impurity = impurity
        return best

    def leaf(self, members: list[int], counts: list[int], prediction: int) -> TracedNode:
        node = self.nodes.create(len(members), str(prediction + 1))
        node.note(str(counts[prediction]) + " of " + str(len(members)))
        node.mark("done")
        self.rules.append(Rule(-1, 0.0, prediction))
        return node

    def grow(self, members: list[int], box: Box, depth: int, parent: TracedNode, side: str) -> TracedNode:
        """Build the subtree for the sample `members`, which all lie in `box`, and hang it under `parent`."""
        self.t.enter("grow", depth=depth, points=len(members))
        self.plane.path("region", outline(box), closed=True, state="active")
        counts = self.counts(members)
        prediction = majority(counts)
        threshold = None
        if counts[prediction] < len(members) and depth < self.max_depth:
            # The random part of a random forest: this split may only look at one feature, drawn at random.
            axis = self.prng.next_int(2)
            self.t.set("feature", AXES[axis])
            threshold = self.best_threshold(members, axis)
        if threshold is None:
            node = self.leaf(members, counts, prediction)
            parent.set_child(side, node)
            self.t.exit()
            return node

        test = AXES[axis] + " < " + decimal(threshold)
        node = self.nodes.create(len(members), test)
        self.rules.append(Rule(axis, threshold, prediction))
        parent.set_child(side, node)
        name = "tree " + str(len(self.roots) + 1) + ": " + test
        self.lines.append(name)
        self.plane.path(name, boundary(axis, threshold, box))

        below = [i for i in members if self.coordinate(i, axis) < threshold]
        above = [i for i in members if self.coordinate(i, axis) >= threshold]
        if axis == 0:
            self.grow(below, Box(box.x_low, threshold, box.y_low, box.y_high), depth + 1, node, "left")
            self.grow(above, Box(threshold, box.x_high, box.y_low, box.y_high), depth + 1, node, "right")
        else:
            self.grow(below, Box(box.x_low, box.x_high, box.y_low, threshold), depth + 1, node, "left")
            self.grow(above, Box(box.x_low, box.x_high, threshold, box.y_high), depth + 1, node, "right")
        self.t.exit()
        return node

    def plant(self, vote: TracedNode, whole: Box) -> list[bool]:
        """Grow one more tree on a bootstrap sample: n points drawn at random with replacement. Returns which were drawn."""
        sample = [self.prng.next_int(len(self.points)) for _ in range(len(self.points))]
        drawn = [False] * len(self.points)
        for i in sample:
            drawn[i] = True
        # Points never drawn are "out of bag": this tree does not see them.
        out = [self.points[i] for i in range(len(self.points)) if not drawn[i]]
        self.plane.mark_all(self.points, "idle")
        self.plane.mark_all(out, "rejected")
        self.t.set("out of bag", len(out))
        self.lines = []
        root = self.grow(sample, whole, 0, vote, "tree " + str(len(self.roots) + 1))
        self.roots.append(root)
        self.plane.path("region", [])
        for name in self.lines:
            self.plane.path(name, [])
        return drawn

    def predict_tree(self, root: TracedNode, x: float, y: float, name: str | None = None) -> int:
        """Walk one tree from its root to a leaf, going left whenever the node's test passes. `name` shows the walk."""
        node = root
        while True:
            if name is not None:
                self.nodes.pointer(name, node)
            rule = self.rules[node.id]
            if rule.axis < 0:
                return rule.prediction
            value = x if rule.axis == 0 else y
            node = node.left if value < rule.threshold else node.right

    def share(self, x: float, y: float) -> float:
        """The fraction of the trees so far that vote for class 2 at (x, y)."""
        votes = 0
        for root in self.roots:
            if self.predict_tree(root, x, y) == 1:
                votes += 1
        return votes / len(self.roots)


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("data", input["plane"])
    points = []
    labels = []
    for x, y, label in input["points"]:
        point = plane.add(float(x), float(y))
        plane.group(point, label)
        points.append(point)
        labels.append(label)
    trees = input["trees"]
    nodes = t.nodes("forest", "tree")
    queries = input["queries"]
    votes = t.table("votes", ["query " + str(q + 1) for q in range(len(queries))], ["tree " + str(k + 1) for k in range(trees)] + ["forest"])
    t.set("depth limit", input["max_depth"])

    forest = Forest(plane, nodes, t, points, labels, input["max_depth"], Prng(input["seed"]))
    vote = nodes.create(trees, "vote")
    forest.rules.append(Rule(-1, 0.0, 0))  # the vote node is not a test
    whole = Box(plane.x_min(), plane.x_max(), plane.y_min(), plane.y_max())
    in_bag = []
    for k in range(trees):
        t.set("tree", k + 1)
        in_bag.append(forest.plant(vote, whole))
        plane.set_field(21, 21, forest.share)
    plane.mark_all(points, "idle")
    t.set("feature", None)

    # Each point is judged by the trees that never saw it: an honest estimate of the error on new data.
    wrong = 0
    judged = 0
    for i in range(len(points)):
        ballot = [0] * forest.classes
        for k in range(trees):
            if not in_bag[k][i]:
                ballot[forest.predict_tree(forest.roots[k], plane.x(points[i]), plane.y(points[i]))] += 1
        if sum(ballot) > 0:
            judged += 1
            if majority(ballot) != labels[i]:
                wrong += 1
    t.set("out of bag", None)
    t.set("out-of-bag errors", str(wrong) + " of " + str(judged))

    for q in range(len(queries)):
        x = float(queries[q][0])
        y = float(queries[q][1])
        query = plane.add(x, y, "query " + str(q + 1), "diamond")
        ballot = [0] * forest.classes
        for k in range(trees):
            choice = forest.predict_tree(forest.roots[k], x, y, "query")
            votes.set(q, k, choice + 1)
            ballot[choice] += 1
        winner = majority(ballot)
        votes.set(q, trees, winner + 1)
        votes.mark(q, trees, "done")
        plane.group(query, winner)
    if len(queries) > 0:
        nodes.drop("query")
