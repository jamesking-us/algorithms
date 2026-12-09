"""k-d tree, quadtree, binomial and Fibonacci heaps, sweep-line intersections and Delaunay, against brute force."""

import heapq
import io
import json
from itertools import combinations
from pathlib import Path

import pytest
from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.spatial_and_heaps import (
    binomial_operations,
    delaunay_points,
    fibonacci_operations,
    kd_points_and_query,
    quadtree_points,
    segments,
)
from topics.geometry import sweep_line_intersections, voronoi_and_delaunay
from topics.trees import binomial_heap, fibonacci_heap, kd_tree, quadtree

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
TOPICS = {
    "trees/kd-tree": kd_tree,
    "trees/quadtree": quadtree,
    "trees/binomial-heap": binomial_heap,
    "trees/fibonacci-heap": fibonacci_heap,
    "geometry/sweep-line-intersections": sweep_line_intersections,
    "geometry/voronoi-and-delaunay": voronoi_and_delaunay,
}

seeds = st.integers(min_value=0, max_value=2**63)
grid_point = st.tuples(st.integers(0, 20), st.integers(0, 20))


def traced(run, input: dict) -> list[dict]:
    out = io.StringIO()
    run(input, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


@pytest.mark.parametrize("topic", sorted(TOPICS))
def test_presets_are_watchable(topic):
    meta = json.loads((CATALOG / topic / "topic.json").read_text())
    assert 3 <= len(meta["inputs"]) <= 4
    for preset in meta["inputs"]:
        input = json.loads((CATALOG / topic / "inputs" / f"{preset['id']}.json").read_text())
        events = traced(TOPICS[topic].run, input)
        assert 30 <= len(events) <= 500, (preset["id"], len(events))


# -- k-d tree --------------------------------------------------------------------------


def kd_build(points: list[tuple[int, int]]) -> tuple[kd_tree.KdTree, list[int]]:
    t = Tracer.none()
    plane = t.plane("plane", {"x_min": 0, "x_max": 20, "y_min": 0, "y_max": 20})
    ids = [plane.add(x, y) for x, y in points]
    tree = kd_tree.KdTree(t, plane, [p[0] for p in points], [p[1] for p in points])
    tree.build(ids, (0, 0, 20, 20))
    return tree, ids


def check_kd_order(tree: kd_tree.KdTree, node, lo: list[int | None], hi: list[int | None]) -> int:
    """Every point lies within the bounds its ancestors set; returns the subtree's size."""
    if node is None:
        return 0
    p = tree.point[node.id]
    for axis in (0, 1):
        c = tree.coord(p, axis)
        assert lo[axis] is None or c >= lo[axis]
        assert hi[axis] is None or c <= hi[axis]
    axis = tree.axis[node.id]
    c = tree.coord(p, axis)
    left_hi = list(hi)
    left_hi[axis] = c
    right_lo = list(lo)
    right_lo[axis] = c
    left = check_kd_order(tree, node.left, lo, left_hi)
    right = check_kd_order(tree, node.right, right_lo, hi)
    assert abs(left - right) <= 1  # split at the median
    return 1 + left + right


@given(points=st.lists(grid_point, min_size=1, max_size=20))
def test_kd_tree_holds_every_point_in_order(points):
    tree, _ = kd_build(points)
    assert check_kd_order(tree, tree.root, [None, None], [None, None]) == len(points)


@given(points=st.lists(grid_point, min_size=1, max_size=20), query=grid_point)
def test_kd_nearest_matches_brute_force(points, query):
    tree, _ = kd_build(points)
    best = tree.nearest(-1, query[0], query[1])
    distance = lambda p: (p[0] - query[0]) ** 2 + (p[1] - query[1]) ** 2
    assert distance(points[best]) == min(distance(p) for p in points)


@given(points=st.lists(grid_point, min_size=1, max_size=20), a=grid_point, b=grid_point)
def test_kd_range_matches_brute_force(points, a, b):
    tree, _ = kd_build(points)
    box = (min(a[0], b[0]), min(a[1], b[1]), max(a[0], b[0]), max(a[1], b[1]))
    found = tree.search(box)
    expected = [i for i, (x, y) in enumerate(points) if box[0] <= x <= box[2] and box[1] <= y <= box[3]]
    assert sorted(found) == expected


@given(seed=seeds)
def test_kd_generated_inputs_run(seed):
    traced(kd_tree.run, kd_points_and_query(Prng(seed)))


# -- quadtree --------------------------------------------------------------------------


def quad_build(input: dict) -> quadtree.Quadtree:
    t = Tracer.none()
    size = input["size"]
    plane = t.plane("plane", {"x_min": 0, "x_max": size, "y_min": 0, "y_max": size})
    xs = [p[0] for p in input["points"]]
    ys = [p[1] for p in input["points"]]
    tree = quadtree.Quadtree(t, plane, xs, ys, size, input["capacity"])
    for i in range(len(xs)):
        tree.insert(plane.add(xs[i], ys[i]))
    return tree


@given(seed=seeds)
def test_quadtree_squares_hold_their_points(seed):
    input = quadtree_points(Prng(seed))
    tree = quad_build(input)
    held = []
    for square in tree.squares:
        if square.children:
            assert not square.points
            assert sum(child.size for child in square.children) == 2 * square.size
        else:
            assert len(square.points) <= input["capacity"]
        for p in square.points:
            x, y = input["points"][p]
            assert square.x <= x < square.x + square.size and square.y <= y < square.y + square.size
        held.extend(square.points)
    assert sorted(held) == list(range(len(input["points"])))


@given(seed=seeds, box=st.tuples(st.integers(0, 63), st.integers(0, 63), st.integers(0, 63), st.integers(0, 63)))
def test_quadtree_range_matches_brute_force(seed, box):
    input = quadtree_points(Prng(seed))
    tree = quad_build(input)
    x1, y1, x2, y2 = box
    box = (min(x1, x2), min(y1, y2), max(x1, x2), max(y1, y2))
    found = tree.search(box)
    expected = [i for i, (x, y) in enumerate(input["points"]) if box[0] <= x <= box[2] and box[1] <= y <= box[3]]
    assert sorted(found) == expected


# -- binomial heap ---------------------------------------------------------------------


def binomial_size(node) -> int:
    """Check that the tree under node is a heap-ordered binomial tree; return its size."""
    children = node.children()
    for k, child in enumerate(reversed(children)):
        assert child.child_count() == k  # children of a Bk root are B(k-1), ..., B0
        assert child.peek() >= node.peek()
    total = 1 + sum(binomial_size(child) for child in children)
    assert total == 2 ** len(children)
    return total


def check_binomial(heap: binomial_heap.BinomialHeap) -> None:
    degrees = [root.child_count() for root in heap.roots]
    assert degrees == sorted(set(degrees))
    assert sum(binomial_size(root) for root in heap.roots) == heap.size
    assert sum(2 ** d for d in degrees) == heap.size  # one tree for each 1 bit


@given(seed=seeds)
def test_binomial_heap_matches_heapq(seed):
    input = binomial_operations(Prng(seed))
    t = Tracer.none()
    nodes = t.nodes("heap", "tree")
    heap = binomial_heap.BinomialHeap(t, nodes, "H1")
    reference: list[int] = []
    for key in input["first"]:
        heap.insert(key)
        heapq.heappush(reference, key)
    other = binomial_heap.BinomialHeap(t, nodes, "H2")
    others: list[int] = []
    for key in input.get("second", []):
        other.insert(key)
        others.append(key)
    check_binomial(heap)
    check_binomial(other)
    for operation in input["operations"]:
        if operation[0] == "insert":
            heap.insert(operation[1])
            heapq.heappush(reference, operation[1])
        elif operation[0] == "extract_min":
            expected = heapq.heappop(reference) if reference else None
            assert heap.extract_min() == expected
        else:
            heap.union(other.roots, other.head)
            heap.size += other.size
            for key in others:
                heapq.heappush(reference, key)
        check_binomial(heap)
    assert heap.size == len(reference)


# -- Fibonacci heap --------------------------------------------------------------------


def fibonacci(k: int) -> int:
    a, b = 0, 1
    for _ in range(k):
        a, b = b, a + b
    return a


def check_fibonacci(heap: fibonacci_heap.FibonacciHeap) -> None:
    def size(node, parent) -> int:
        assert heap.parent[node.id] is parent
        if parent is not None:
            assert node.peek() >= parent.peek()
        total = 1 + sum(size(child, node) for child in node.children())
        assert total >= fibonacci(node.child_count() + 2)  # the bound that gives the heap its name
        return total

    assert sum(size(root, None) for root in heap.roots) == heap.size
    for root in heap.roots:
        assert not heap.marked[root.id]
    if heap.roots:
        assert heap.min.peek() == min(root.peek() for root in heap.roots)


@given(seed=seeds)
def test_fibonacci_heap_matches_a_sorted_list(seed):
    input = fibonacci_operations(Prng(seed))
    t = Tracer.none()
    heap = fibonacci_heap.FibonacciHeap(t, t.nodes("heap", "tree"))
    reference: list[int] = []
    for operation in input["operations"]:
        if operation[0] == "insert":
            heap.insert(operation[1])
            reference.append(operation[1])
        elif operation[0] == "extract_min":
            assert heap.extract_min() == min(reference)
            reference.remove(min(reference))
        else:
            heap.decrease_key(operation[1], operation[2])
            reference[reference.index(operation[1])] = operation[2]
        check_fibonacci(heap)
    assert heap.size == len(reference)


# -- sweep-line intersections ----------------------------------------------------------


def brute_force_crossings(segs: list[list[int]]) -> set[tuple[int, int]]:
    def side(a, b, c):
        value = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
        return (value > 0) - (value < 0)

    found = set()
    for i, j in combinations(range(len(segs)), 2):
        a, b = segs[i][:2], segs[i][2:]
        c, d = segs[j][:2], segs[j][2:]
        if side(a, b, c) * side(a, b, d) < 0 and side(c, d, a) * side(c, d, b) < 0:
            found.add((i, j))
    return found


@settings(max_examples=60)
@given(seed=seeds)
def test_sweep_finds_exactly_the_crossings(seed):
    input = segments(Prng(seed))
    t = Tracer.none()
    plane = t.plane("plane", input["plane"])
    segs = input["segments"]
    ends = [plane.add(s[0], s[1]) for s in segs], [plane.add(s[2], s[3]) for s in segs]
    sweep = sweep_line_intersections.Sweep(t, plane, segs)
    found = sweep.run(*ends)
    assert {(min(a, b), max(a, b)) for a, b in found} == brute_force_crossings(segs)
    assert len(found) == len(set(found))
    # Only neighbours are tested: at most a few tests per event.
    assert sweep.tested <= 2 * (2 * len(segs) + len(found))


# -- Delaunay and Voronoi --------------------------------------------------------------


def brute_force_delaunay(points: list[tuple[int, int]]) -> set[frozenset]:
    """Triangles whose circumcircle holds no other point, by the same determinant written out."""
    found = set()
    for a, b, c in combinations(points, 3):
        area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
        if area == 0:
            continue
        if area < 0:
            b, c = c, b
        empty = True
        for d in points:
            if d in (a, b, c):
                continue
            m = [[p[0] - d[0], p[1] - d[1], (p[0] - d[0]) ** 2 + (p[1] - d[1]) ** 2] for p in (a, b, c)]
            det = (m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1])
                   - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0])
                   + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]))
            if det > 0:
                empty = False
        if empty:
            found.add(frozenset((a, b, c)))
    return found


@settings(max_examples=40, deadline=None)
@given(seed=seeds)
def test_bowyer_watson_matches_brute_force(seed):
    input = delaunay_points(Prng(seed))
    points = [tuple(p) for p in input["points"]]
    t = Tracer.none()
    plane = t.plane("plane", input["plane"])
    delaunay = voronoi_and_delaunay.Delaunay(t, plane, [p[0] for p in points], [p[1] for p in points])
    triangles = delaunay.triangulate()
    mine = {frozenset(points[v] for v in triangle) for triangle in triangles}
    assert len(mine) == len(triangles)
    assert mine == brute_force_delaunay(points)
    # Euler: a triangulation of n points with h on the hull has 2n - 2 - h triangles.
    if len(points) >= 3:
        edges = {frozenset((t[k], t[(k + 1) % 3])) for t in triangles for k in range(3)}
        assert len(points) - len(edges) + len(triangles) == 1


@settings(max_examples=20, deadline=None)
@given(seed=seeds)
def test_voronoi_has_one_edge_per_delaunay_edge(seed):
    input = delaunay_points(Prng(seed))
    events = traced(voronoi_and_delaunay.run, input)
    paths = {e["name"] for e in events if e["op"] == "plane.path" and e["points"]}
    voronoi = [n for n in paths if n.startswith(("voronoi ", "ray "))]
    edges = [n for n in paths if n.startswith("edge ")]
    remaining = set()
    for e in events:
        if e["op"] == "plane.path" and e["name"].startswith("edge "):
            if e["points"]:
                remaining.add(e["name"])
            else:
                remaining.discard(e["name"])
    assert edges  # something was drawn
    assert len(voronoi) == len(remaining)
