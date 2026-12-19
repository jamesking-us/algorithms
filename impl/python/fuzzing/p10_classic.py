from algoviz import Prng

from . import generator

SMALL_PRIMES = [5, 7, 11, 13, 17, 19, 23]
WORDS = ["the", "a", "cat", "dog", "sat", "ran", "mat", "sun", "red", "big"]


def random_graph(prng: Prng, n: int, extra: int, weighted: bool, connected: bool) -> dict:
    """n nodes; a random spanning tree if `connected`, then up to `extra` more edges, with no repeats or loops."""
    edges: list[list[int]] = []
    seen: set[tuple[int, int]] = set()

    def add(u: int, v: int) -> None:
        if u != v and (min(u, v), max(u, v)) not in seen:
            seen.add((min(u, v), max(u, v)))
            edges.append([u, v, 1 + prng.next_int(5)] if weighted else [u, v])

    if connected:
        for v in range(1, n):
            add(prng.next_int(v), v)
    for _ in range(extra):
        add(prng.next_int(n), prng.next_int(n))
    if not edges and n > 1:
        add(0, 1)
    return {"directed": False, "nodes": [{"label": chr(ord("A") + u)} for u in range(n)], "edges": edges}


@generator("graphs/approximation-algorithms")
def approximation_problem(prng: Prng) -> dict:
    """A vertex cover on up to 9 nodes, a set cover of up to 12 elements by up to 7 sets, or a Christofides tour
    of 3 to 8 distinct points on an 11 by 11 grid."""
    kind = prng.next_int(3)
    if kind == 0:
        n = 2 + prng.next_int(8)
        return {"problem": "vertex cover", "graph": random_graph(prng, n, prng.next_int(2 * n), False, prng.next_int(2) == 0)}
    if kind == 1:
        elements = 1 + prng.next_int(12)
        count = 2 + prng.next_int(6)
        items = [sorted({1 + prng.next_int(elements) for _ in range(prng.next_int(elements + 1))}) for _ in range(count)]
        for e in range(1, elements + 1):
            if not any(e in s for s in items):
                k = prng.next_int(count)
                items[k] = sorted(items[k] + [e])
        return {"problem": "set cover", "elements": elements,
                "sets": [{"name": f"S{k + 1}", "items": items[k]} for k in range(count)]}
    n = 3 + prng.next_int(6)
    points: list[list[int]] = []
    while len(points) < n:
        p = [prng.next_int(11), prng.next_int(11)]
        if p not in points:
            points.append(p)
    return {"problem": "christofides", "size": 10, "points": points}


@generator("optimization/online-algorithms")
def online_problem(prng: Prng) -> dict:
    """Ski rental with any price and season, a secretary search over 2 to 25 candidates, or paging with 1 to 4
    frames on a random or adversarial request string."""
    kind = prng.next_int(3)
    if kind == 0:
        price = 2 + prng.next_int(14)
        return {"problem": "ski rental", "price": price, "days": 1 + prng.next_int(3 * price)}
    if kind == 1:
        return {"problem": "secretary", "n": 2 + prng.next_int(24), "trials": 10 + prng.next_int(150),
                "seed": prng.next_int(1 << 30)}
    frames = 1 + prng.next_int(4)
    length = 1 + prng.next_int(24)
    if prng.next_int(2) == 0:
        return {"problem": "paging", "frames": frames, "adversary": length}
    pages = frames + 1 + prng.next_int(3)
    return {"problem": "paging", "frames": frames,
            "requests": "".join(chr(ord("A") + prng.next_int(pages)) for _ in range(length))}


@generator("graphs/karger-min-cut")
def karger_graph(prng: Prng) -> dict:
    """2 to 9 nodes with weights 1 to 5, usually connected, up to 20 runs with up to 3 shown in full."""
    n = 2 + prng.next_int(8)
    graph = random_graph(prng, n, prng.next_int(2 * n), True, prng.next_int(5) > 0)
    return {"graph": graph, "runs": 1 + prng.next_int(20), "shown": prng.next_int(4), "seed": prng.next_int(1 << 30)}


@generator("mathematics/alias-method")
def alias_distribution(prng: Prng) -> dict:
    """1 to 8 outcomes with weights 1 to 30, up to 3000 samples."""
    n = 1 + prng.next_int(8)
    labels = list(WORDS)
    prng.shuffle(labels)
    weights = [1 + prng.next_int(30) for _ in range(n)]
    if prng.next_int(4) == 0:
        weights = [weights[0]] * n  # all equal
    return {"labels": labels[:n], "weights": weights, "samples": 1 + prng.next_int(3000), "shown": prng.next_int(9),
            "seed": prng.next_int(1 << 30)}


@generator("mathematics/kahan-summation")
def kahan_terms(prng: Prng) -> dict:
    """1 to 30 whole numbers, each exactly a double: a mix of large ones up to about 2^56 (of either sign) and small
    ones, so that every running sum stays far inside 64 bits."""
    terms = []
    for _ in range(1 + prng.next_int(30)):
        roll = prng.next_int(4)
        if roll == 0:
            power = 40 + prng.next_int(17)
            step = 1 << max(0, power - 52)  # the spacing of doubles at this size: every term is exactly a double
            value = (1 << power) + prng.next_int(1000) * step
        elif roll == 1:
            value = (1 << 52) + prng.next_int(1 << 20)
        else:
            value = 1 + prng.next_int(9)
        terms.append(-value if prng.next_int(3) == 0 else value)
    return {"terms": terms}


@generator("mathematics/shamir-secret-sharing")
def shamir_scheme(prng: Prng) -> dict:
    """A prime below 24, a threshold of 2 to 4, up to 7 shares, and k or k - 1 of them used, one perhaps changed."""
    p = SMALL_PRIMES[prng.next_int(len(SMALL_PRIMES))]
    k = 2 + prng.next_int(3)
    n = min(p - 1, k + prng.next_int(4))
    if n < k:
        k = n
    xs = list(range(1, n + 1))
    prng.shuffle(xs)
    use = xs[: k - prng.next_int(2)]
    corrupt = []
    if use and prng.next_int(3) == 0:
        corrupt = [[use[prng.next_int(len(use))], prng.next_int(p)]]
    return {"prime": p, "secret": prng.next_int(p), "k": k, "n": n, "seed": prng.next_int(1 << 30), "use": use,
            "corrupt": corrupt}


@generator("optimization/bin-packing")
def bin_items(prng: Prng) -> dict:
    """1 to 10 items, each no larger than a capacity of 5 to 15."""
    capacity = 5 + prng.next_int(11)
    return {"capacity": capacity, "items": [1 + prng.next_int(capacity) for _ in range(1 + prng.next_int(10))]}


@generator("geometry/space-filling-curves")
def curve_query(prng: Prng) -> dict:
    """A grid of order 1 to 3, a point and a query rectangle inside it."""
    order = 1 + prng.next_int(3)
    n = 1 << order
    x = sorted([prng.next_int(n), prng.next_int(n)])
    y = sorted([prng.next_int(n), prng.next_int(n)])
    return {"order": order, "point": [prng.next_int(n), prng.next_int(n)], "query": [x[0], y[0], x[1], y[1]]}
