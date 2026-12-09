"""Decision tree: classify points by asking one "is this coordinate below that threshold?" question after another."""

import math
from dataclasses import dataclass

from algoviz import TracedNode, TracedNodes, TracedPlane, Tracer

AXES = ["x", "y"]


@dataclass
class Rule:
    """What one node of the tree does: the test `axis < threshold`, or in a leaf (axis -1) only a prediction."""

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
    """The class with the most points; the earliest of several equally common."""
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


class DecisionTree:
    """A classification tree over points of the plane, grown greedily by Gini impurity."""

    def __init__(self, plane: TracedPlane, tree: TracedNodes, t: Tracer, points: list[int], labels: list[int], max_depth: int) -> None:
        self.plane = plane
        self.tree = tree
        self.t = t
        self.points = points
        self.labels = labels
        self.classes = max(labels) + 1
        self.max_depth = max_depth
        self.rules: list[Rule] = []  # indexed by node id
        self.splits = 0

    def coordinate(self, i: int, axis: int) -> float:
        return self.plane.x(self.points[i]) if axis == 0 else self.plane.y(self.points[i])

    def counts(self, members: list[int]) -> list[int]:
        """How many of the points belong to each class."""
        counts = [0] * self.classes
        for i in members:
            counts[self.labels[i]] += 1
        return counts

    def best_split(self, members: list[int], box: Box) -> Rule | None:
        """Try a threshold halfway between each two neighbouring values on each axis and keep the purest split.

        The impurity of a split is the Gini impurity of its two sides, weighted by their sizes.
        Of equally good splits the first one tried wins. None if every point is in the same place.
        """
        best: Rule | None = None
        best_impurity = 0.0
        for axis in range(2):
            values = sorted({self.coordinate(i, axis) for i in members})
            for k in range(len(values) - 1):
                threshold = (values[k] + values[k + 1]) / 2.0
                below = self.counts([i for i in members if self.coordinate(i, axis) < threshold])
                above = self.counts([i for i in members if self.coordinate(i, axis) >= threshold])
                impurity = (sum(below) * gini(below) + sum(above) * gini(above)) / len(members)
                self.plane.path("candidate", boundary(axis, threshold, box))
                self.t.set("impurity", impurity)
                if best is None or impurity < best_impurity:
                    best = Rule(axis, threshold, -1)
                    best_impurity = impurity
                    self.plane.path("best so far", boundary(axis, threshold, box), state="path")
        if best is not None:
            self.plane.path("candidate", [])
            self.plane.path("best so far", [])
            self.t.set("impurity", best_impurity)
        return best

    def grow(self, members: list[int], box: Box, depth: int, parent: TracedNode | None, side: str) -> TracedNode:
        """Build the subtree for the points `members`, which all lie in `box`, and hang it under `parent`."""
        self.t.enter("grow", depth=depth, points=len(members))
        self.plane.path("region", outline(box), closed=True, state="active")
        counts = self.counts(members)
        prediction = majority(counts)
        split = None
        if counts[prediction] < len(members) and depth < self.max_depth:
            split = self.best_split(members, box)

        if split is None:
            # A leaf: every point that arrives here is given the class most common among the training points.
            node = self.tree.create(len(members), str(prediction + 1))
            node.note(str(counts[prediction]) + " of " + str(len(members)))
            node.mark("done")
            self.rules.append(Rule(-1, 0.0, prediction))
            if parent is not None:
                parent.set_child(side, node)
            self.t.exit()
            return node

        test = AXES[split.axis] + " < " + decimal(split.threshold)
        node = self.tree.create(len(members), test)
        self.rules.append(Rule(split.axis, split.threshold, prediction))
        if parent is not None:
            parent.set_child(side, node)
        self.splits += 1
        self.plane.path("split " + str(self.splits) + ": " + test, boundary(split.axis, split.threshold, box))

        # Points that pass the test go left, the rest go right, and each side is grown on its own.
        below = [i for i in members if self.coordinate(i, split.axis) < split.threshold]
        above = [i for i in members if self.coordinate(i, split.axis) >= split.threshold]
        if split.axis == 0:
            self.grow(below, Box(box.x_low, split.threshold, box.y_low, box.y_high), depth + 1, node, "left")
            self.grow(above, Box(split.threshold, box.x_high, box.y_low, box.y_high), depth + 1, node, "right")
        else:
            self.grow(below, Box(box.x_low, box.x_high, box.y_low, split.threshold), depth + 1, node, "left")
            self.grow(above, Box(box.x_low, box.x_high, split.threshold, box.y_high), depth + 1, node, "right")
        self.t.exit()
        return node

    def predict(self, root: TracedNode, x: float, y: float, name: str | None = None) -> int:
        """Walk from the root to a leaf, going left whenever the node's test passes. `name` shows the walk."""
        node = root
        while True:
            if name is not None:
                self.tree.pointer(name, node)
            rule = self.rules[node.id]
            if rule.axis < 0:
                return rule.prediction
            value = x if rule.axis == 0 else y
            node = node.left if value < rule.threshold else node.right

    def training_errors(self, root: TracedNode) -> int:
        """How many of the training points the tree gets wrong."""
        wrong = 0
        for i in range(len(self.points)):
            if self.predict(root, self.coordinate(i, 0), self.coordinate(i, 1)) != self.labels[i]:
                wrong += 1
        return wrong


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("data", input["plane"])
    points = []
    labels = []
    for x, y, label in input["points"]:
        point = plane.add(float(x), float(y))
        plane.group(point, label)
        points.append(point)
        labels.append(label)
    tree = t.nodes("tree", "tree")
    t.set("depth limit", input["max_depth"])

    model = DecisionTree(plane, tree, t, points, labels, input["max_depth"])
    whole = Box(plane.x_min(), plane.x_max(), plane.y_min(), plane.y_max())
    root = model.grow(list(range(len(points))), whole, 0, None, "")
    plane.path("region", [])
    t.set("impurity", None)
    t.set("training errors", model.training_errors(root))

    for x, y in input["queries"]:
        query = plane.add(float(x), float(y), "query", "diamond")
        plane.group(query, model.predict(root, float(x), float(y), "query"))
    if len(input["queries"]) > 0:
        tree.drop("query")
