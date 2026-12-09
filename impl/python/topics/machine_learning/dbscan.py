"""DBSCAN: grow each cluster outward from points with enough close neighbours; what no cluster reaches is noise."""

from algoviz import TracedPlane, TracedQueue, Tracer, fmath

UNVISITED = -2
NOISE = -1


def neighbours(plane: TracedPlane, points: list[int], p: int, eps: float) -> list[int]:
    """Every point within eps of point p, p itself included, in input order."""
    near = []
    for q in range(len(points)):
        dx = plane.x(points[q]) - plane.x(points[p])
        dy = plane.y(points[q]) - plane.y(points[p])
        if dx * dx + dy * dy <= eps * eps:
            near.append(q)
    return near


def circle(cx: float, cy: float, radius: float) -> list[tuple[float, float]]:
    """Positions around a circle, close enough together to draw it."""
    sides = 40
    around = []
    for s in range(sides):
        angle = 2.0 * fmath.PI * s / sides
        around.append((cx + radius * fmath.cos(angle), cy + radius * fmath.sin(angle)))
    return around


class Dbscan:
    """One run of DBSCAN over the points of a plane."""

    def __init__(self, plane: TracedPlane, queue: TracedQueue, t: Tracer, points: list[int], eps: float, min_points: int) -> None:
        self.plane = plane
        self.queue = queue
        self.t = t
        self.points = points
        self.eps = eps
        self.min_points = min_points
        self.labels = [UNVISITED] * len(points)  # the cluster of each point, or NOISE
        self.core = [False] * len(points)
        self.clusters = 0

    def dense_around(self, p: int) -> list[int] | None:
        """Count the points within eps of p. With at least min_points, p is a core point: return them. Otherwise None."""
        centre = self.points[p]
        reach = "reach of point " + str(p)
        self.plane.path(reach, circle(self.plane.x(centre), self.plane.y(centre), self.eps), closed=True)
        near = neighbours(self.plane, self.points, p, self.eps)
        self.t.set("neighbours", len(near))
        if len(near) < self.min_points:
            self.plane.path(reach, [])
            return None
        self.core[p] = True
        return near

    def claim(self, near: list[int], cluster: int) -> None:
        """The neighbours of a core point belong to its cluster. Those not seen before will be examined in turn."""
        for q in near:
            if self.labels[q] == NOISE:
                # Seen before and found not to be a core point: it joins as a border point, and the search stops there.
                self.labels[q] = cluster
                self.plane.mark(self.points[q], "idle")
                self.plane.group(self.points[q], cluster)
            elif self.labels[q] == UNVISITED:
                self.labels[q] = cluster
                self.plane.group(self.points[q], cluster)
                self.plane.mark(self.points[q], "frontier")
                self.queue.push(q)

    def cluster(self) -> list[int]:
        """Label every point with the number of its cluster, or with NOISE."""
        for p in range(len(self.points)):
            if self.labels[p] != UNVISITED:
                continue
            near = self.dense_around(p)
            if near is None:
                self.labels[p] = NOISE  # for now: a cluster found later may still reach it
                self.plane.mark(self.points[p], "rejected")
                continue
            # A core point that belongs to no cluster yet starts a new one.
            cluster = self.clusters
            self.clusters += 1
            self.t.set("clusters", self.clusters)
            self.labels[p] = cluster
            self.plane.group(self.points[p], cluster)
            self.claim(near, cluster)
            while not self.queue.empty():
                q = self.queue.pop()
                self.plane.mark(self.points[q], "idle")
                near = self.dense_around(q)
                if near is not None:
                    self.claim(near, cluster)  # a core point: the cluster grows through it
        return self.labels


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("data", input["plane"])
    points = [plane.add(float(x), float(y)) for x, y in input["points"]]
    queue = t.queue("to visit")
    t.set("eps", input["eps"])
    t.set("min_points", input["min_points"])
    search = Dbscan(plane, queue, t, points, float(input["eps"]), input["min_points"])
    labels = search.cluster()
    t.set("neighbours", None)
    t.set("core points", sum(1 for is_core in search.core if is_core))
    t.set("border points", sum(1 for p in range(len(points)) if labels[p] != NOISE and not search.core[p]))
    t.set("noise points", sum(1 for label in labels if label == NOISE))
