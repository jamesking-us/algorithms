from algoviz import Prng

from . import generator


def random_tree(prng: Prng, n: int) -> dict:
    """A random tree on n nodes, often stretched into long paths, its edges in shuffled order."""
    stretch = prng.next_int(3)  # 0: any parent; otherwise mostly the node just before, for depth
    edges = []
    for v in range(1, n):
        parent = v - 1 if stretch > 0 and prng.next_int(4) > 0 else prng.next_int(v)
        edges.append([parent, v])
    prng.shuffle(edges)
    nodes = [{"label": str(v), "x": (v % 5) / 5 + 0.1, "y": (v // 5) / 5 + 0.1} for v in range(n)]
    return {"directed": False, "nodes": nodes, "edges": edges}


@generator("trees/min-max-heap")
def min_max_heap_operations(prng: Prng) -> dict:
    """A small capacity, inserts in random, rising or falling order with repeats, and deletes from both ends past empty."""
    capacity = 1 + prng.next_int(15)
    order = prng.next_int(3)
    values = [prng.next_int(50) for _ in range(prng.next_int(18))]
    if order == 1:
        values.sort()
    elif order == 2:
        values.sort(reverse=True)
    operations: list[list] = [["insert", v] for v in values]
    names = ["delete_min", "delete_max", "delete_max", "insert"]
    for _ in range(prng.next_int(14)):
        name = names[prng.next_int(len(names))]
        operations.append([name, prng.next_int(50)] if name == "insert" else [name])
    return {"capacity": capacity, "operations": operations}


@generator("trees/tournament-tree")
def tournament_tree_runs(prng: Prng) -> dict:
    """One to seven sorted runs of different lengths, some empty, over a small range so that ties are common."""
    runs = []
    for _ in range(1 + prng.next_int(7)):
        run = sorted(prng.next_int(20) for _ in range(prng.next_int(6)))
        runs.append(run)
    return {"runs": runs}


@generator("trees/sqrt-decomposition")
def sqrt_decomposition_operations(prng: Prng) -> dict:
    """One to thirty values, and range sums and point updates anywhere, including single positions and the whole array."""
    n = 1 + prng.next_int(30)
    values = [prng.next_int(60) for _ in range(n)]
    operations: list[list] = []
    for _ in range(prng.next_int(8)):
        if prng.next_int(3) == 0:
            operations.append(["update", prng.next_int(n), prng.next_int(60)])
        else:
            lo = prng.next_int(n)
            operations.append(["range_sum", lo, lo + prng.next_int(n - lo)])
    return {"values": values, "operations": operations}


@generator("trees/heavy-light-decomposition")
def heavy_light_input(prng: Prng) -> dict:
    """A random tree of up to twenty nodes with values, any root, and a few path queries, some from a node to itself."""
    n = 1 + prng.next_int(20)
    values = [1 + prng.next_int(9) for _ in range(n)]
    queries = [[prng.next_int(n), prng.next_int(n)] for _ in range(1 + prng.next_int(4))]
    return {"tree": random_tree(prng, n), "root": prng.next_int(n), "values": values, "queries": queries}


@generator("trees/centroid-decomposition")
def centroid_decomposition_input(prng: Prng) -> dict:
    """A random tree of up to twenty nodes and any node to start from."""
    n = 1 + prng.next_int(20)
    return {"tree": random_tree(prng, n), "start": prng.next_int(n)}


@generator("trees/wavelet-tree")
def wavelet_tree_operations(prng: Prng) -> dict:
    """An alphabet of 1 to 16 values, up to fourteen of them, and k-th smallest and rank queries on any range."""
    sigma = 1 << prng.next_int(5)
    n = 1 + prng.next_int(14)
    values = [prng.next_int(sigma) for _ in range(n)]
    operations: list[list] = []
    for _ in range(prng.next_int(5)):
        lo = prng.next_int(n)
        hi = lo + prng.next_int(n - lo)
        if prng.next_int(2) == 0:
            operations.append(["kth_smallest", lo, hi, 1 + prng.next_int(hi - lo + 1)])
        else:
            operations.append(["rank", prng.next_int(sigma), lo, hi])
    return {"sigma": sigma, "values": values, "operations": operations}


@generator("trees/van-emde-boas-tree")
def van_emde_boas_operations(prng: Prng) -> dict:
    """A universe of 2, 4, 16 or 256, inserts with repeats and successors that hit, miss and run off the end."""
    universe = [2, 4, 16, 16, 256][prng.next_int(5)]
    operations: list[list] = []
    for _ in range(prng.next_int(16)):
        name = "insert" if prng.next_int(3) > 0 else "successor"
        operations.append([name, prng.next_int(universe)])
    return {"universe": universe, "operations": operations}


@generator("trees/r-tree")
def r_tree_input(prng: Prng) -> dict:
    """Up to sixteen small rectangles, some of them points or lines, capacity 2 to 5, and a few searches."""
    rectangles = []
    for _ in range(prng.next_int(17)):
        x = prng.next_int(36)
        y = prng.next_int(36)
        rectangles.append([x, y, x + prng.next_int(6), y + prng.next_int(6)])
    searches = []
    for _ in range(prng.next_int(4)):
        x = prng.next_int(36)
        y = prng.next_int(36)
        searches.append([x, y, x + prng.next_int(16), y + prng.next_int(16)])
    plane = {"x_min": 0, "x_max": 42, "y_min": 0, "y_max": 42}
    return {"plane": plane, "capacity": 2 + prng.next_int(4), "rectangles": rectangles, "searches": searches}
