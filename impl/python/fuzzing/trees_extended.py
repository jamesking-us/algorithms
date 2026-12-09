from algoviz import Prng

from . import generator


def short_values(prng: Prng, low: int, high: int, most: int) -> list[int]:
    """One to `most` values in [low, high], often with repeats."""
    return [low + prng.next_int(high - low + 1) for _ in range(1 + prng.next_int(most))]


def some_ranges(prng: Prng, n: int, count: int) -> list[list[int]]:
    ranges = []
    for _ in range(count):
        lo = prng.next_int(n)
        ranges.append([lo, lo + prng.next_int(n - lo)])
    return ranges


@generator("trees/sparse-table")
def sparse_table_input(prng: Prng) -> dict:
    """Up to twenty values with repeats, and a few ranges of any length."""
    values = short_values(prng, -9, 30, 20)
    return {"values": values, "queries": some_ranges(prng, len(values), prng.next_int(5))}


@generator("trees/cartesian-tree")
def cartesian_tree_input(prng: Prng) -> dict:
    """Up to sixteen values, sometimes rising or falling, with repeats, and a few ranges."""
    values = short_values(prng, 0, 12, 16)
    order = prng.next_int(4)
    if order == 1:
        values.sort()
    elif order == 2:
        values.sort(reverse=True)
    return {"values": values, "queries": some_ranges(prng, len(values), prng.next_int(4))}


@generator("trees/order-statistic-tree")
def order_statistic_tree_input(prng: Prng) -> dict:
    """Inserts in random or rising order with repeats, then selections (some out of range) and ranks."""
    keys = [prng.next_int(40) for _ in range(prng.next_int(14))]
    if prng.next_int(3) == 0:
        keys.sort()
    operations: list[list] = [["insert", key] for key in keys]
    for _ in range(prng.next_int(8)):
        if prng.next_int(2) == 0:
            operations.append(["select", prng.next_int(len(keys) + 2)])
        else:
            operations.append(["rank", prng.next_int(40)])
        if prng.next_int(4) == 0:
            operations.append(["insert", prng.next_int(40)])
    return {"operations": operations}


@generator("trees/ternary-search-tree")
def ternary_search_tree_input(prng: Prng) -> dict:
    """Words over four letters, so that prefixes are shared, with searches and prefix searches among them."""
    names = ["insert", "insert", "insert", "contains", "with_prefix"]
    operations = []
    for _ in range(prng.next_int(14)):
        name = names[prng.next_int(len(names))]
        word = "".join("abcd"[prng.next_int(4)] for _ in range(1 + prng.next_int(4)))
        operations.append([name, word])
    return {"operations": operations}


@generator("trees/lazy-segment-tree")
def lazy_segment_tree_input(prng: Prng) -> dict:
    """Up to twelve values, then range additions (some negative) and range sums in any order."""
    values = short_values(prng, -9, 20, 12)
    n = len(values)
    operations: list[list] = []
    for lo, hi in some_ranges(prng, n, prng.next_int(8)):
        if prng.next_int(2) == 0:
            operations.append(["add", lo, hi, prng.next_int(21) - 10])
        else:
            operations.append(["sum", lo, hi])
    return {"values": values, "operations": operations}


@generator("trees/persistent-segment-tree")
def persistent_segment_tree_input(prng: Prng) -> dict:
    """Up to ten values, updates made from any earlier version, and sums over any version."""
    values = short_values(prng, -9, 20, 10)
    n = len(values)
    versions = 1
    operations: list[list] = []
    for _ in range(prng.next_int(7)):
        if prng.next_int(2) == 0:
            operations.append(["update", prng.next_int(versions), prng.next_int(n), prng.next_int(30) - 9])
            versions += 1
        else:
            lo = prng.next_int(n)
            operations.append(["sum", prng.next_int(versions), lo, lo + prng.next_int(n - lo)])
    return {"values": values, "operations": operations}


@generator("trees/lowest-common-ancestor")
def lowest_common_ancestor_input(prng: Prng) -> dict:
    """A random tree of up to sixteen nodes, often stretched into long paths, its edges in shuffled order, and a few queries."""
    n = 1 + prng.next_int(16)
    stretch = prng.next_int(3)  # 0: any parent; otherwise mostly the node just before, for depth
    edges = []
    for v in range(1, n):
        parent = v - 1 if stretch > 0 and prng.next_int(4) > 0 else prng.next_int(v)
        edges.append([parent, v, 1])
    prng.shuffle(edges)
    nodes = [{"label": str(v), "x": (v % 4) / 4 + 0.1, "y": (v // 4) / 4 + 0.1} for v in range(n)]
    queries = [[prng.next_int(n), prng.next_int(n)] for _ in range(1 + prng.next_int(4))]
    return {"tree": {"directed": False, "nodes": nodes, "edges": edges}, "root": prng.next_int(n), "queries": queries}
