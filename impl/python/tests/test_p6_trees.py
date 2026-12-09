"""The sixth group of tree topics, each checked against an independent model."""

import bisect
import io
import json

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer

t = Tracer.none()


def random_tree_spec(parents: list[int]) -> dict:
    """A tree in the standard graph shape: node v + 1 hangs from parents[v] (taken modulo v + 1)."""
    n = len(parents) + 1
    edges = [[parents[v] % (v + 1), v + 1] for v in range(n - 1)]
    nodes = [{"label": str(v), "x": 0.5, "y": 0.5} for v in range(n)]
    return {"directed": False, "nodes": nodes, "edges": edges}


def adjacency(spec: dict) -> list[list[int]]:
    adj: list[list[int]] = [[] for _ in spec["nodes"]]
    for u, v in spec["edges"]:
        adj[u].append(v)
        adj[v].append(u)
    return adj


trees = st.lists(st.integers(0, 1000), max_size=24)


# -- min-max heap ----------------------------------------------------------------------

from topics.trees.min_max_heap import MinMaxHeap, is_min_level  # noqa: E402


def is_min_max_heap(items: list[int]) -> bool:
    """Every value on a min level is at most everything below it; on a max level, at least."""
    for i in range(len(items)):
        stack = [2 * i + 1, 2 * i + 2]
        while stack:
            j = stack.pop()
            if j >= len(items):
                continue
            if is_min_level(i) and items[i] > items[j] or not is_min_level(i) and items[i] < items[j]:
                return False
            stack += [2 * j + 1, 2 * j + 2]
    return True


@given(st.integers(1, 20), st.lists(st.tuples(st.sampled_from(["insert", "insert", "delete_min", "delete_max"]),
                                              st.integers(0, 40)), max_size=60))
def test_min_max_heap_matches_a_sorted_list(capacity, operations):
    heap = MinMaxHeap(t, capacity)
    model: list[int] = []
    for name, value in operations:
        if name == "insert":
            assert heap.insert(value) == (len(model) < capacity)
            if len(model) < capacity:
                bisect.insort(model, value)
        elif name == "delete_min":
            assert heap.delete_min() == (model.pop(0) if model else None)
        else:
            assert heap.delete_max() == (model.pop() if model else None)
        assert sorted(heap.to_list()) == model
        assert is_min_max_heap(heap.to_list())


def test_min_max_levels_alternate():
    assert [is_min_level(i) for i in range(15)] == [True] + [False] * 2 + [True] * 4 + [False] * 8


# -- tournament tree -------------------------------------------------------------------

from topics.trees.tournament_tree import TournamentTree  # noqa: E402


@given(st.lists(st.lists(st.integers(0, 30), max_size=8), min_size=1, max_size=9))
def test_tournament_tree_merges_like_sorted(runs):
    runs = [sorted(run) for run in runs]
    tree = TournamentTree(t, runs)
    tree.build()
    assert tree.merge() == sorted(v for run in runs for v in run)


@given(st.lists(st.lists(st.integers(0, 5), max_size=6), min_size=1, max_size=6))
def test_tournament_tree_is_stable(runs):
    """Equal values leave in run order: the left run wins a tie, so (value, run) pairs come out sorted."""
    runs = [sorted(run) for run in runs]
    out = io.StringIO()
    tree = TournamentTree(Tracer(out), runs)
    tree.build()
    merged = tree.merge()
    events = [json.loads(line) for line in out.getvalue().splitlines()]
    winners = [ord(e["value"][-1]) - ord("A") for e in events if e.get("op") == "var" and e["name"] == "winner"]
    assert sorted(zip(merged, winners)) == list(zip(merged, winners))
    assert sorted(winners) == sorted(r for r, run in enumerate(runs) for _ in run)


# -- square-root decomposition ---------------------------------------------------------

from topics.trees.sqrt_decomposition import SqrtDecomposition  # noqa: E402


@given(st.lists(st.integers(0, 100), min_size=1, max_size=40), st.lists(st.tuples(st.booleans(), st.integers(0, 10**6),
                                                                                  st.integers(0, 10**6), st.integers(0, 100)),
                                                                        max_size=30))
def test_sqrt_decomposition_matches_slices(values, operations):
    values = list(values)
    blocks = SqrtDecomposition(t, values)
    n = len(values)
    assert blocks.size * blocks.size >= n and (blocks.size - 1) * (blocks.size - 1) < n
    for is_update, a, b, value in operations:
        if is_update:
            values[a % n] = value
            blocks.update(a % n, value)
        else:
            lo, hi = sorted((a % n, b % n))
            assert blocks.range_sum(lo, hi) == sum(values[lo:hi + 1])
        assert blocks.to_list() == values
        for k in range(blocks.count):
            assert blocks.blocks.peek(k) == sum(values[k * blocks.size:(k + 1) * blocks.size])


# -- heavy-light decomposition ---------------------------------------------------------

from topics.trees.heavy_light_decomposition import HeavyLight  # noqa: E402


def path_between(adj: list[list[int]], a: int, b: int) -> list[int]:
    """The nodes on the path from a to b, by breadth-first search from a."""
    parent = {a: a}
    queue = [a]
    for u in queue:
        for v in adj[u]:
            if v not in parent:
                parent[v] = u
                queue.append(v)
    path = [b]
    while path[-1] != a:
        path.append(parent[path[-1]])
    return path


@given(trees, st.data())
def test_heavy_light_path_sums_match_a_walk(parents, data):
    spec = random_tree_spec(parents)
    n = len(spec["nodes"])
    values = data.draw(st.lists(st.integers(1, 9), min_size=n, max_size=n))
    root = data.draw(st.integers(0, n - 1))
    hld = HeavyLight(t, t.graph("tree", spec), root, t.array("values", values))
    adj = adjacency(spec)
    for _ in range(4):
        a = data.draw(st.integers(0, n - 1))
        b = data.draw(st.integers(0, n - 1))
        assert hld.path_sum(a, b) == sum(values[v] for v in path_between(adj, a, b))


@given(trees, st.data())
def test_heavy_light_chains_are_contiguous_and_light_edges_halve(parents, data):
    spec = random_tree_spec(parents)
    n = len(spec["nodes"])
    root = data.draw(st.integers(0, n - 1))
    hld = HeavyLight(t, t.graph("tree", spec), root, t.array("values", [1] * n))
    assert sorted(hld.pos) == list(range(n))
    for v in range(n):
        if v != root:
            p = hld.parent[v]
            if hld.head[v] == hld.head[p]:
                assert hld.pos[v] == hld.pos[p] + 1  # down a heavy edge: the next position
            else:
                assert hld.head[v] == v and 2 * hld.size[v] <= hld.size[p]  # a light edge at least halves
    # Every root path crosses at most log2(n) light edges.
    for v in range(n):
        light = 0
        while v != root:
            if hld.head[v] == v:
                light += 1
            v = hld.parent[v]
        assert (1 << light) <= n


# -- centroid decomposition ------------------------------------------------------------

from topics.trees.centroid_decomposition import CentroidDecomposition  # noqa: E402


def pieces_without(adj: list[list[int]], alive: set[int], c: int) -> list[set[int]]:
    """The components of the alive nodes once c is taken out."""
    left = alive - {c}
    out = []
    while left:
        start = min(left)
        seen = {start}
        stack = [start]
        while stack:
            u = stack.pop()
            for v in adj[u]:
                if v in left and v not in seen:
                    seen.add(v)
                    stack.append(v)
        out.append(seen)
        left -= seen
    return out


@given(trees, st.data())
def test_centroid_decomposition_removes_true_centroids(parents, data):
    spec = random_tree_spec(parents)
    n = len(spec["nodes"])
    adj = adjacency(spec)
    decomposition = CentroidDecomposition(t, t.graph("tree", spec))
    root = decomposition.decompose(data.draw(st.integers(0, n - 1)))
    assert sorted(decomposition.order) == list(range(n))

    # Replay: each centroid, in the order found, must split the piece it was found in into halves at most.
    def check(node, piece: set[int], depth: int) -> None:
        c = node.peek()
        assert c in piece
        parts = pieces_without(adj, piece, c)
        assert all(2 * len(part) <= len(piece) for part in parts)
        children = [node.child(str(k)) for k in range(len(parts))]
        assert node.child(str(len(parts))) is None
        assert (1 << depth) <= n  # the centroid tree is at most log2(n) + 1 levels deep
        for child in children:
            part = next(p for p in parts if child.peek() in p)
            check(child, part, depth + 1)

    check(root, set(range(n)), 0)


# -- wavelet tree ----------------------------------------------------------------------

from topics.trees.wavelet_tree import WaveletTree, ordinal  # noqa: E402


@given(st.integers(0, 4), st.data())
def test_wavelet_tree_answers_like_sorting_and_counting(bits, data):
    sigma = 1 << bits
    values = data.draw(st.lists(st.integers(0, sigma - 1), min_size=1, max_size=20))
    tree = WaveletTree(t, sigma, values)
    n = len(values)
    assert [tree.table.value(3 * tree.levels, i) for i in range(n)] == sorted(values)  # the last level is sorted
    for _ in range(6):
        lo = data.draw(st.integers(0, n - 1))
        hi = data.draw(st.integers(lo, n - 1))
        k = data.draw(st.integers(1, hi - lo + 1))
        assert tree.kth_smallest(lo, hi, k) == sorted(values[lo:hi + 1])[k - 1]
        c = data.draw(st.integers(0, sigma - 1))
        assert tree.rank(c, lo, hi) == values[lo:hi + 1].count(c)


def test_ordinals():
    assert [ordinal(k) for k in [1, 2, 3, 4, 11, 12, 13, 21, 22, 101, 111]] == [
        "1st", "2nd", "3rd", "4th", "11th", "12th", "13th", "21st", "22nd", "101st", "111th"]


# -- van Emde Boas tree ----------------------------------------------------------------

from topics.trees.van_emde_boas_tree import VanEmdeBoasTree  # noqa: E402


@given(st.sampled_from([2, 4, 16, 256]), st.data())
def test_van_emde_boas_matches_a_sorted_set(universe, data):
    tree = VanEmdeBoasTree(t, universe)
    model: list[int] = []
    for _ in range(data.draw(st.integers(0, 40))):
        x = data.draw(st.integers(0, universe - 1))
        if data.draw(st.booleans()):
            tree.insert(x)
            if x not in model:
                bisect.insort(model, x)
        else:
            after = model[bisect.bisect_right(model, x):]
            assert tree.successor(x) == (after[0] if after else None)
        assert tree.to_list() == model
        if model:
            assert tree.root.box.peek_key(0) == model[0]
            assert tree.root.box.peek_key(tree.root.box.key_count() - 1) == model[-1]


# -- R-tree ----------------------------------------------------------------------------

from topics.trees.r_tree import RTree, overlaps  # noqa: E402

rectangles = st.lists(st.tuples(st.integers(0, 36), st.integers(0, 36), st.integers(0, 8), st.integers(0, 8)),
                      max_size=30)


def plane():
    return t.plane("plane", {"x_min": 0, "x_max": 45, "y_min": 0, "y_max": 45})


@given(st.integers(2, 5), rectangles, st.data())
def test_r_tree_search_matches_a_scan_and_the_tree_stays_balanced(capacity, rects, data):
    tree = RTree(t, plane(), capacity)
    for x, y, w, h in rects:
        tree.insert((x, y, x + w, y + h))
    depths = set()

    def walk(node, depth):
        if node is not tree.root:
            assert tree.minimum <= len(node.entries) <= capacity
        else:
            assert len(node.entries) <= capacity
        covered = [tree.rects[e] if node.leaf else tree.nodes[e].mbr for e in node.entries]
        for r in covered:  # the node's box covers every entry
            assert node.mbr[0] <= r[0] and node.mbr[1] <= r[1] and r[2] <= node.mbr[2] and r[3] <= node.mbr[3]
        if node.leaf:
            depths.add(depth)
            return list(node.entries)
        found = []
        for e in node.entries:
            assert tree.nodes[e].parent is node
            found += walk(tree.nodes[e], depth + 1)
        return found

    assert sorted(walk(tree.root, 0)) == list(range(len(rects)))
    assert len(depths) <= 1  # every leaf at the same depth
    for _ in range(3):
        x = data.draw(st.integers(0, 40))
        y = data.draw(st.integers(0, 40))
        q = (x, y, x + data.draw(st.integers(0, 20)), y + data.draw(st.integers(0, 20)))
        assert sorted(tree.search(q)) == [i for i, r in enumerate(tree.rects) if overlaps(r, q)]
