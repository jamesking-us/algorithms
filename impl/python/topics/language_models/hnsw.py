"""HNSW: an index for approximate nearest-neighbour search. Every point is linked to a few near
neighbours in layer 0, and a random few points are also linked in sparser layers above. A search
hops greedily through the upper layers, then explores layer 0 with a small beam."""

from algoviz import Prng, TracedPlane, Tracer

NAMES = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"


class Hnsw:
    """A hierarchical navigable small world graph over points in the plane.

    A point has at most `m` links in each upper layer and 2 x m in layer 0. Links go both ways.
    """

    def __init__(self, t: Tracer, extent: int, layers: int, m: int, ef_construction: int, prng: Prng) -> None:
        self.t = t
        self.m = m
        self.ef_construction = ef_construction
        self.prng = prng
        # One plane for each layer, the top layer first. Each is the square from 0 to `extent`.
        self.planes: list[TracedPlane] = []
        for layer in range(layers - 1, -1, -1):
            spec = {"x_min": 0, "x_max": extent, "y_min": 0, "y_max": extent, "x_label": f"layer {layer}"}
            self.planes.insert(0, t.plane(f"layer {layer}", spec))
        self.xs: list[float] = []
        self.ys: list[float] = []
        self.links: list[list[list[int]]] = [[] for _ in range(layers)]  # links[layer][p]: p's neighbours there
        self.dot: list[list[int]] = [[] for _ in range(layers)]  # dot[layer][p]: p's number on that layer's plane
        self.entry = -1  # where every search starts: a point of the top layer in use
        self.top = -1  # the top layer in use
        self.far: list[float] = []  # squared distance from the query of the search in progress, or -1
        self.marker: list[int] = [-1] * layers  # the query's dot on each plane
        self.measured = 0

    # -- distances -----------------------------------------------------------------

    def between(self, a: int, b: int) -> float:
        """The squared distance between two points of the index."""
        dx = self.xs[a] - self.xs[b]
        dy = self.ys[a] - self.ys[b]
        return dx * dx + dy * dy

    def measure(self, p: int, qx: float, qy: float, layer: int) -> None:
        """Work out how far point p is from the query, unless this search has done so already."""
        if self.far[p] >= 0.0:
            return
        dx = self.xs[p] - qx
        dy = self.ys[p] - qy
        self.far[p] = dx * dx + dy * dy
        self.measured += 1
        self.planes[layer].pair(self.marker[layer], self.dot[layer][p])
        self.t.set("distances measured", self.measured)

    def nearer(self, a: int, b: int) -> bool:
        """Is a nearer the query than b? Of two equally near, the one added first counts as nearer."""
        return self.far[a] < self.far[b] or (self.far[a] == self.far[b] and a < b)

    def put_in_order(self, items: list[int], p: int) -> None:
        """Insert p into a list kept nearest first."""
        place = len(items)
        while place > 0 and self.nearer(p, items[place - 1]):
            place -= 1
        items.insert(place, p)

    # -- searching one layer -------------------------------------------------------

    def search_layer(self, qx: float, qy: float, entries: list[int], ef: int, layer: int) -> list[int]:
        """The up to `ef` nearest points to the query that a walk from `entries` finds in one layer, nearest first.

        `beam` holds the best found so far and `candidates` the points whose links are still to
        be followed. With ef = 1 this is a greedy walk: move to a nearer neighbour until there is none.
        """
        plane = self.planes[layer]
        seen = [False] * len(self.xs)
        beam: list[int] = []
        candidates: list[int] = []
        for p in entries:
            self.measure(p, qx, qy, layer)
            seen[p] = True
            self.put_in_order(beam, p)
            self.put_in_order(candidates, p)
            plane.mark(self.dot[layer][p], "frontier")
        while candidates:
            c = candidates.pop(0)
            if len(beam) >= ef and self.nearer(beam[-1], c):
                break  # every point still waiting is farther than the worst of the beam
            plane.mark(self.dot[layer][c], "active")
            for e in self.links[layer][c]:
                if seen[e]:
                    continue
                seen[e] = True
                self.measure(e, qx, qy, layer)
                if len(beam) < ef or self.nearer(e, beam[-1]):
                    self.put_in_order(beam, e)
                    self.put_in_order(candidates, e)
                    plane.mark(self.dot[layer][e], "frontier")
                    if len(beam) > ef:
                        dropped = beam.pop()
                        if dropped != c:
                            plane.mark(self.dot[layer][dropped], "visited")
                else:
                    plane.mark(self.dot[layer][e], "visited")
            plane.mark(self.dot[layer][c], "frontier" if c in beam else "visited")
        return beam

    # -- building ------------------------------------------------------------------

    def toss_level(self) -> int:
        """The top layer of a new point: one layer higher with probability 1/m, again and again."""
        level = 0
        while level < len(self.planes) - 1 and self.prng.next_int(self.m) == 0:
            level += 1
        return level

    def capacity(self, layer: int) -> int:
        return 2 * self.m if layer == 0 else self.m

    def link(self, a: int, b: int, layer: int) -> None:
        self.links[layer][a].append(b)
        self.links[layer][b].append(a)
        self.planes[layer].path(link_name(a, b), [(self.xs[a], self.ys[a]), (self.xs[b], self.ys[b])])

    def unlink(self, a: int, b: int, layer: int) -> None:
        self.links[layer][a].remove(b)
        self.links[layer][b].remove(a)
        self.planes[layer].path(link_name(a, b), [])

    def connect(self, p: int, e: int, layer: int) -> None:
        """Link the new point p to e. If e then has too many links, it gives up its longest one."""
        self.link(p, e, layer)
        if len(self.links[layer][e]) > self.capacity(layer):
            longest = self.links[layer][e][0]
            for other in self.links[layer][e]:
                if self.between(e, other) >= self.between(e, longest):
                    longest = other
            self.unlink(e, longest, layer)

    def insert(self, x: float, y: float) -> int:
        """Add a point: toss for its top layer, find its nearest neighbours in each of its layers, link to them."""
        p = len(self.xs)
        self.xs.append(x)
        self.ys.append(y)
        level = self.toss_level()
        for layer in range(len(self.planes)):
            self.links[layer].append([])
            self.dot[layer].append(-1)
        for layer in range(level, -1, -1):
            self.dot[layer][p] = self.planes[layer].add(x, y, NAMES[p])
        if self.entry < 0:
            self.entry = p
            self.top = level
            return p

        self.far = [-1.0] * len(self.xs)
        nearest = [self.entry]
        self.t.pause()  # the searches of an insertion are not shown; the query at the end is shown in full
        for layer in range(self.top, level, -1):
            nearest = self.search_layer(x, y, nearest, 1, layer)
        self.t.resume()
        for layer in range(min(level, self.top), -1, -1):
            self.t.pause()
            nearest = self.search_layer(x, y, nearest, self.ef_construction, layer)
            self.t.resume()
            for e in nearest[: self.m]:
                self.connect(p, e, layer)
        if level > self.top:
            self.entry = p
            self.top = level
        return p

    # -- querying ------------------------------------------------------------------

    def search(self, qx: float, qy: float, ef: int) -> list[int]:
        """The up to `ef` nearest points the index finds for the query, nearest first."""
        self.far = [-1.0] * len(self.xs)
        self.measured = 0
        for layer in range(self.top, -1, -1):
            self.marker[layer] = self.planes[layer].add(qx, qy, "q", "diamond")
            self.planes[layer].mark(self.marker[layer], "target")
        nearest = [self.entry]
        for layer in range(self.top, 0, -1):
            nearest = self.search_layer(qx, qy, nearest, 1, layer)
        return self.search_layer(qx, qy, nearest, ef, 0)


def link_name(a: int, b: int) -> str:
    """A link's name, the same whichever end it is seen from."""
    return f"{NAMES[min(a, b)]}-{NAMES[max(a, b)]}"


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "In the beam")
    t.legend("active", "Following its links")
    t.legend("visited", "Measured and passed over")
    t.legend("path", "Answer")
    t.legend("done", "True nearest, missed")
    t.legend("target", "Query")
    index = Hnsw(t, input["extent"], input["layers"], input["m"], input["ef_construction"], Prng(input["seed"]))
    for x, y in input["points"]:
        index.insert(float(x), float(y))
    t.set("points", len(input["points"]))
    if index.entry < 0:
        return

    qx = float(input["query"][0])
    qy = float(input["query"][1])
    t.set("ef", input["ef"])
    found = index.search(qx, qy, input["ef"])
    answer = found[0]
    index.planes[0].mark(index.dot[0][answer], "path")

    # Brute force for comparison: measure every point. Only a strictly nearer one counts as a miss.
    truth = answer
    for p in range(len(index.xs)):
        dp = (index.xs[p] - qx) * (index.xs[p] - qx) + (index.ys[p] - qy) * (index.ys[p] - qy)
        dt = (index.xs[truth] - qx) * (index.xs[truth] - qx) + (index.ys[truth] - qy) * (index.ys[truth] - qy)
        if dp < dt:
            truth = p
    t.set("brute force measures", len(index.xs))
    if truth == answer:
        t.note(f"{NAMES[answer]} is the true nearest neighbour, found after measuring {index.measured} of {len(index.xs)} points")
    else:
        index.planes[0].mark(index.dot[0][truth], "done")
        t.note(f"The search settled on {NAMES[answer]}, but {NAMES[truth]} is nearer: no link led from the beam to it")
