"""Learned index: a model of "where in the sorted array is this key?" in place of a search tree.

Fit a straight line of position against key by least squares and record the largest error it makes on
the stored keys. A lookup predicts a position and binary-searches only the window of that many slots
either side. The two-stage version uses the first line to choose one of a few second-stage lines, each
fitted to its own stretch of keys and each with its own, smaller, error bound.
"""

from algoviz import TracedArray, TracedGrid, TracedPlane, Tracer

KEYS, ERROR = 0, 1  # columns of the models table


class Line:
    """position = slope * key + intercept, fitted to `count` keys, and wrong by at most `error` slots on them."""

    def __init__(self, slope: float, intercept: float, count: int) -> None:
        self.slope = slope
        self.intercept = intercept
        self.count = count
        self.error = 0


def predict(line: Line, key: int, size: int) -> int:
    """The slot the line predicts for a key, rounded and kept inside an array of `size` slots."""
    p = line.slope * key + line.intercept
    if p <= 0.0:
        return 0
    if p >= size - 1:
        return size - 1
    return int(p + 0.5)


def fit(keys: list[int], first: int, count: int, size: int) -> Line:
    """The least-squares line through the points (keys[i], i) for the `count` slots from `first` on."""
    if count == 0:
        return Line(0.0, 0.0, 0)
    mean_key = 0.0
    mean_slot = 0.0
    for i in range(first, first + count):
        mean_key += keys[i]
        mean_slot += i
    mean_key /= count
    mean_slot /= count
    spread = 0.0  # the sum of (key - mean)^2
    together = 0.0  # the sum of (key - mean) * (slot - mean)
    for i in range(first, first + count):
        spread += (keys[i] - mean_key) * (keys[i] - mean_key)
        together += (keys[i] - mean_key) * (i - mean_slot)
    slope = together / spread if spread > 0.0 else 0.0
    line = Line(slope, mean_slot - slope * mean_key, count)
    for i in range(first, first + count):
        miss = abs(i - predict(line, keys[i], size))
        if miss > line.error:
            line.error = miss
    return line


class LearnedIndex:
    def __init__(self, keys: list[int], capacity: int, stages: int, leaves: int, plane: TracedPlane, t: Tracer) -> None:
        self.t = t
        self.plane = plane
        self.stages = stages
        self.leaves = leaves
        self.size = len(keys)
        self.keys: TracedArray = t.array("keys", keys + [0] * (capacity - len(keys)))
        if capacity > len(keys):
            self.keys.extent(len(keys), capacity)
        rows = ["one line"] + [f"leaf {leaf}" for leaf in range(leaves)] if stages == 2 else ["line"]
        self.models: TracedGrid = t.table("models", rows, ["keys", "max error"])
        self.points = [plane.add(key, i) for i, key in enumerate(keys)]
        self.root = Line(0.0, 0.0, 0)
        self.leaf_lines: list[Line] = []
        self.trained_size = 0
        self.stale = 0  # inserts since the models were fitted
        self.slack = 0  # how many of those the error bounds have been widened for
        self.probes = [0, 0, 0]  # by binary search, by the one line, by the two stages
        self.marked: list[int] = []  # slots marked as found or missed
        self.train()

    def stored(self) -> list[int]:
        return [self.keys.peek(i) for i in range(self.size)]

    def segment(self, line: Line, low: int, high: int, shift: int) -> list[tuple[float, float]]:
        """The line between two keys, moved up by `shift` slots, for drawing."""
        return [(low, line.slope * low + line.intercept + shift), (high, line.slope * high + line.intercept + shift)]

    def show_root(self) -> None:
        keys = self.stored()
        bound = self.root.error + self.slack
        self.models.set(0, KEYS, self.root.count)
        self.models.set(0, ERROR, bound)
        self.plane.path("line", self.segment(self.root, keys[0], keys[-1], 0), state="active")
        self.plane.path("upper bound", self.segment(self.root, keys[0], keys[-1], bound), state="frontier")
        self.plane.path("lower bound", self.segment(self.root, keys[0], keys[-1], -bound), state="frontier")

    def train(self) -> None:
        """Fit the line to the keys as they are now and, with two stages, a line for each leaf."""
        keys = self.stored()
        self.trained_size = self.size
        self.stale = 0
        self.slack = 0
        self.root = fit(keys, 0, self.size, self.size)
        self.show_root()
        self.leaf_lines = []
        if self.stages == 2:
            # The first line is never steeper downhill than flat, so the keys of one leaf are next to each other.
            start = 0
            for leaf in range(self.leaves):
                end = start
                while end < self.size and self.leaf_of(keys[end]) == leaf:
                    end += 1
                line = fit(keys, start, end - start, self.size)
                self.leaf_lines.append(line)
                self.models.set(1 + leaf, KEYS, line.count)
                self.models.set(1 + leaf, ERROR, line.error)
                for i in range(start, end):
                    self.plane.group(self.points[i], leaf)
                if end > start:
                    self.plane.path(f"leaf {leaf}", self.segment(line, keys[start], keys[end - 1], 0), state="path")
                else:
                    self.plane.path(f"leaf {leaf}", [])
                start = end

    def leaf_of(self, key: int) -> int:
        """The second-stage line the first line sends a key to."""
        return predict(self.root, key, self.trained_size) * self.leaves // self.trained_size

    def search(self, name: str, key: int, lo: int, hi: int) -> tuple[int, int]:
        """Binary search for the key in slots lo..hi. Returns its slot, or -1, and the number of keys looked at."""
        probes = 0
        found = -1
        self.keys.range(name, lo, hi)
        while lo <= hi and found < 0:
            mid = (lo + hi) // 2
            probes += 1
            value = self.keys.get(mid)
            if value == key:
                found = mid
            elif value < key:
                lo = mid + 1
                self.keys.range(name, lo, hi)
            else:
                hi = mid - 1
                self.keys.range(name, lo, hi)
        self.keys.range(name, 0, -1)
        return found, probes

    def window(self, name: str, key: int, line: Line, bound: int) -> tuple[int, int]:
        """Predict a slot for the key and search only within `bound` slots of it."""
        guess = predict(line, key, self.size)
        self.keys.pointer("predicted", guess)
        lo = guess - bound if guess - bound > 0 else 0
        hi = guess + bound if guess + bound < self.size - 1 else self.size - 1
        found, probes = self.search(name, key, lo, hi)
        self.keys.pointer("predicted", -1)
        return found, probes

    def lookup(self, key: int) -> list[int]:
        """Look the key up by binary search, by the one line and, with two stages, by a leaf's line.
        Returns the slot each of them found, -1 for none."""
        self.t.set("looking for", key)
        found, probes = self.search("binary search", key, 0, self.size - 1)
        answers = [found]
        self.probes[0] += probes
        self.t.set("probes: binary search", self.probes[0])
        found, probes = self.window("one line", key, self.root, self.root.error + self.slack)
        answers.append(found)
        self.probes[1] += probes
        self.t.set("probes: one line", self.probes[1])
        if self.stages == 2:
            line = self.leaf_lines[self.leaf_of(key)]
            if line.count == 0:
                found, probes = -1, 0  # no stored key is sent to this leaf, so this one is not stored
            else:
                found, probes = self.window("two stages", key, line, line.error)
            answers.append(found)
            self.probes[2] += probes
            self.t.set("probes: two stages", self.probes[2])
        if answers[-1] >= 0:
            self.keys.mark(answers[-1], "done")
            self.marked.append(answers[-1])
        elif answers[0] >= 0:
            self.keys.mark(answers[0], "target")
            self.marked.append(answers[0])
            self.t.note(f"{key} is stored in slot {answers[0]}, but the model looked only where its old error bound "
                        "allowed: the key is missed")
        return answers

    def insert(self, key: int) -> None:
        """Put a new key in its sorted place. Every later key moves up one slot, and the models know nothing of it."""
        for i in self.marked:
            self.keys.mark(i, "idle")  # the marks would stay behind while the keys move on
        self.marked = []
        at = 0
        while at < self.size and self.keys.peek(at) < key:
            at += 1
        for i in range(self.size, at, -1):
            self.keys.set(i, self.keys.peek(i - 1))
        self.keys.set(at, key)
        self.size += 1
        for i in range(at, len(self.points)):
            self.plane.move(self.points[i], self.plane.x(self.points[i]), i + 1)
        self.points.insert(at, self.plane.add(key, at))
        self.stale += 1
        if self.stages == 2:
            self.t.note("A leaf's bound says nothing about a new key at its edge, so the two-stage model is fitted again")
            self.train()

    def widen(self) -> None:
        """Allow for the inserts since training: each moved a stored key by at most one slot."""
        self.slack = self.stale
        self.show_root()


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Fitted line")
    t.legend("frontier", "Error bound")
    t.legend("path", "Second-stage line")
    t.legend("done", "Found")
    t.legend("target", "Stored, but missed")
    operations = input["operations"]
    inserts = sum(1 for operation in operations if operation[0] == "insert")
    plane = t.plane("positions", input["plane"])
    index = LearnedIndex(input["keys"], len(input["keys"]) + inserts, input["stages"], input["leaves"], plane, t)
    for operation in operations:
        if operation[0] == "lookup":
            index.lookup(operation[1])
        elif operation[0] == "insert":
            t.note(f"Insert {operation[1]}: the keys after it each move up one slot")
            index.insert(operation[1])
        elif operation[0] == "widen":
            t.note(f"Widen the error bound by {index.stale}, the number of inserts since the line was fitted")
            index.widen()
        elif operation[0] == "retrain":
            t.note("Fit the model again to the keys as they are now")
            index.train()
