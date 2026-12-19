"""Three approximation algorithms with proven guarantees, each compared with the exact optimum found by brute
force: vertex cover from a maximal matching (at most twice optimal), greedy set cover (within a factor
H(largest set) of optimal) and Christofides' tour for metric travelling salesman (at most 1.5 times optimal)."""

import math

from algoviz import TracedGraph, Tracer


def decimal(value: float) -> str:
    """The number to two decimal places without trailing zeros, written the same way in every language."""
    hundredths = math.floor(abs(value) * 100.0 + 0.5)
    text = str(hundredths // 100)
    if hundredths % 100 != 0:
        text += "." + str(hundredths % 100 // 10)
        if hundredths % 10 != 0:
            text += str(hundredths % 10)
    return "-" + text if value < 0.0 and hundredths > 0 else text


def names(labels: list[str]) -> str:
    return ", ".join(labels)


# -- Vertex cover ------------------------------------------------------------------------------------


def matching_cover(g: TracedGraph, t: Tracer) -> list[int]:
    """Walk the edges; whenever neither end of an edge is covered yet, take both ends. Returns the cover."""
    covered = [False] * g.size()
    cover: list[int] = []
    for u, v, _ in g.edges():
        g.inspect(u, v)
        if not covered[u] and not covered[v]:
            covered[u] = True
            covered[v] = True
            cover += [u, v]
            g.mark_edge(u, v, "path")  # no other taken edge shares an end with this one
            g.mark_node(u, "done")
            g.mark_node(v, "done")
            t.set("cover", len(cover))
        else:
            g.mark_edge(u, v, "visited")  # already covered by an end taken earlier
    return cover


def smallest_cover(n: int, edges: list[tuple[int, int, float]]) -> list[int]:
    """The smallest set of nodes touching every edge, by trying every set in order of size."""
    best = list(range(n))
    for mask in range(1 << n):
        if bin(mask).count("1") < len(best) and all((mask >> u) & 1 or (mask >> v) & 1 for u, v, _ in edges):
            best = [u for u in range(n) if (mask >> u) & 1]
    return best


def vertex_cover(input: dict, t: Tracer) -> None:
    t.legend("path", "Taken edge")
    t.legend("done", "In the cover")
    t.legend("visited", "Already covered")
    t.legend("target", "In a smallest cover")
    g = t.graph("g", input["graph"])
    t.note("Take any edge with neither end covered, and put both its ends in the cover")
    cover = matching_cover(g, t)
    taken = len(cover) // 2
    t.note(f"The {taken} taken edges share no ends, so any cover needs a different node for each of them: at least "
           f"{taken} nodes. This cover has {len(cover)}, so it is at most twice the smallest")
    best = smallest_cover(g.size(), g.edges())
    for u in best:
        g.mark_node(u, "target")
    t.set("smallest cover", len(best))
    t.note(f"Trying every set of nodes finds a smallest cover: {names([g.label(u) for u in best])}, {len(best)} nodes. "
           f"The ratio is {decimal(len(cover) / len(best))}")


# -- Set cover ---------------------------------------------------------------------------------------


def greedy_set_cover(table, members: list[list[int]], elements: int, t: Tracer) -> list[int]:
    """Repeatedly take the set that covers the most elements not yet covered. Returns the sets taken."""
    count = len(members)
    new_col = elements  # the column that counts each set's uncovered elements
    covered = [False] * elements
    taken = [False] * count
    chosen: list[int] = []
    remaining = elements
    while remaining > 0:
        best = -1
        best_gain = 0
        for s in range(count):
            if taken[s]:
                continue
            gain = 0
            for e in members[s]:
                if not covered[e]:
                    gain += 1
            table.set(s, new_col, gain)
            if gain > best_gain:
                best = s
                best_gain = gain
        taken[best] = True
        chosen.append(best)
        table.mark(best, new_col, "target")
        for e in members[best]:
            table.mark(best, e, "path")
            if not covered[e]:
                covered[e] = True
                remaining -= 1
                for s in range(count):
                    if s != best and e in members[s]:
                        table.mark(s, e, "rejected")  # covered now: it no longer counts for this set
        t.set("sets taken", len(chosen))
        t.set("uncovered", remaining)
    return chosen


def smallest_set_cover(members: list[list[int]], elements: int) -> list[int]:
    """The fewest sets whose union is everything, by trying every choice of sets."""
    count = len(members)
    best = list(range(count))
    for mask in range(1 << count):
        if bin(mask).count("1") >= len(best):
            continue
        covered = set()
        for s in range(count):
            if (mask >> s) & 1:
                covered.update(members[s])
        if len(covered) == elements:
            best = [s for s in range(count) if (mask >> s) & 1]
    return best


def set_cover(input: dict, t: Tracer) -> None:
    t.legend("target", "Taken")
    t.legend("path", "Covered by a taken set")
    t.legend("rejected", "Already covered")
    elements = input["elements"]
    sets = input["sets"]
    labels = [s["name"] for s in sets]
    members = [[e - 1 for e in s["items"]] for s in sets]
    table = t.table("sets", labels, [str(e + 1) for e in range(elements)] + ["new"])
    for s in range(len(sets)):
        for e in members[s]:
            table.set(s, e, 1)
    t.note("Each round, count the uncovered elements in every set and take the set with the most")
    chosen = greedy_set_cover(table, members, elements, t)
    best = smallest_set_cover(members, elements)
    largest = max(len(m) for m in members)
    bound = 0.0
    for k in range(1, largest + 1):
        bound += 1.0 / k
    t.set("smallest cover", len(best))
    t.note(f"Greedy took {len(chosen)} sets: {names([labels[s] for s in chosen])}. Trying every choice finds "
           f"{len(best)}: {names([labels[s] for s in best])}. The guarantee is a factor of at most "
           f"1 + 1/2 + ... + 1/{largest} = {decimal(bound)}")


# -- Christofides ------------------------------------------------------------------------------------


def distance(points: list[list[int]], a: int, b: int) -> int:
    """City-block distance: a metric, so every detour is at least as long as the direct route."""
    return abs(points[a][0] - points[b][0]) + abs(points[a][1] - points[b][1])


def spanning_tree(points: list[list[int]]) -> list[tuple[int, int]]:
    """Prim's minimum spanning tree from point 0, as (parent, child) pairs in the order they join."""
    n = len(points)
    joined = [False] * n
    key = [-1] * n  # the shortest link from the tree to each point, or -1
    parent = [-1] * n
    key[0] = 0
    order: list[tuple[int, int]] = []
    for _ in range(n):
        u = -1
        for v in range(n):
            if not joined[v] and key[v] >= 0 and (u == -1 or key[v] < key[u]):
                u = v
        joined[u] = True
        if parent[u] >= 0:
            order.append((parent[u], u))
        for v in range(n):
            d = distance(points, u, v)
            if not joined[v] and (key[v] < 0 or d < key[v]):
                key[v] = d
                parent[v] = u
    return order


def best_matching(points: list[list[int]], odd: list[int]) -> list[tuple[int, int]]:
    """The pairing of the odd points with the least total distance, by trying every pairing."""
    if not odd:
        return []
    first = odd[0]
    best: list[tuple[int, int]] = []
    best_length = -1
    for k in range(1, len(odd)):
        rest = best_matching(points, odd[1:k] + odd[k + 1:])
        length = distance(points, first, odd[k]) + sum(distance(points, a, b) for a, b in rest)
        if best_length == -1 or length < best_length:
            best_length = length
            best = [(first, odd[k])] + rest
    return best


def euler_circuit(n: int, links: list[tuple[int, int]]) -> list[int]:
    """Hierholzer's algorithm: a closed walk from point 0 that uses every link exactly once."""
    around: list[list[int]] = [[] for _ in range(n)]  # the links at each point, by number
    for k, (a, b) in enumerate(links):
        around[a].append(k)
        around[b].append(k)
    used = [False] * len(links)
    next_link = [0] * n
    stack = [0]
    circuit: list[int] = []
    while stack:
        u = stack[-1]
        while next_link[u] < len(around[u]) and used[around[u][next_link[u]]]:
            next_link[u] += 1
        if next_link[u] == len(around[u]):
            circuit.append(stack.pop())
        else:
            k = around[u][next_link[u]]
            used[k] = True
            a, b = links[k]
            stack.append(b if a == u else a)
    circuit.reverse()
    return circuit


def tour_length(points: list[list[int]], tour: list[int]) -> int:
    return sum(distance(points, tour[i], tour[(i + 1) % len(tour)]) for i in range(len(tour)))


def shortest_tour(points: list[list[int]]) -> int:
    """The length of the shortest tour, by trying every order of the points after the first."""
    n = len(points)
    best = -1
    order = list(range(1, n))

    def permute(k: int) -> None:
        nonlocal best
        if k == len(order):
            length = tour_length(points, [0] + order)
            if best == -1 or length < best:
                best = length
            return
        for i in range(k, len(order)):
            order[k], order[i] = order[i], order[k]
            permute(k + 1)
            order[k], order[i] = order[i], order[k]

    permute(0)
    return best


def christofides(input: dict, t: Tracer) -> None:
    t.legend("tree", "Spanning tree")
    t.legend("frontier", "Odd degree")
    t.legend("path", "Matching")
    t.legend("done", "Tour")
    points = input["points"]
    n = len(points)
    g = t.empty_graph("g", False)
    for p in range(n):
        g.add_node(chr(ord("A") + p), 0.05 + 0.9 * points[p][0] / input["size"], 0.05 + 0.9 * points[p][1] / input["size"])
    t.note("Distances are city-block distances, which obey the triangle inequality. Step 1: a minimum spanning tree")
    tree = spanning_tree(points)
    tree_weight = 0
    degree = [0] * n
    for a, b in tree:
        g.add_edge(a, b, distance(points, a, b))
        g.mark_edge(a, b, "tree")
        tree_weight += distance(points, a, b)
        degree[a] += 1
        degree[b] += 1
    t.set("tree", tree_weight)
    odd = [p for p in range(n) if degree[p] % 2 == 1]
    for p in odd:
        g.mark_node(p, "frontier")
    t.note(f"Step 2: {len(odd)} points have odd degree. Pair them up as cheaply as possible (tried every pairing)")
    matching = best_matching(points, odd)
    matching_weight = 0
    doubled: list[tuple[int, int]] = []  # tree edges that the matching uses a second time
    for a, b in matching:
        d = distance(points, a, b)
        matching_weight += d
        if (a, b) in tree or (b, a) in tree:
            g.label_edge(a, b, f"{d} x2")  # the tree edge is used twice
            doubled.append((a, b))
        else:
            g.add_edge(a, b, d)
            g.mark_edge(a, b, "path")
    t.set("matching", matching_weight)
    links = tree + matching
    circuit = euler_circuit(n, links)
    walk = t.symbol_list("Euler tour")
    t.note("Step 3: now every point has even degree, so one closed walk uses every edge once")
    for p in circuit:
        walk.append(g.label(p))
    t.note("Step 4: follow the walk, skipping points already visited. By the triangle inequality a shortcut is never longer")
    tour_list = t.symbol_list("tour")
    seen = [False] * n
    tour: list[int] = []
    for p in circuit[:-1]:
        if not seen[p]:
            seen[p] = True
            tour.append(p)
            tour_list.append(g.label(p))
            g.mark_node(p, "done")
    in_tour = [[False] * n for _ in range(n)]
    for i in range(n):
        a, b = tour[i], tour[(i + 1) % n]
        in_tour[a][b] = True
        in_tour[b][a] = True
    for a, b, _ in g.edges():
        if in_tour[a][b]:
            in_tour[a][b] = False  # drawn already
            in_tour[b][a] = False
            g.mark_edge(a, b, "done")
            if (a, b) in doubled or (b, a) in doubled:
                g.label_edge(a, b, None)
        else:
            g.remove_edge(a, b)
    for i in range(n):
        a, b = tour[i], tour[(i + 1) % n]
        if in_tour[a][b]:
            in_tour[a][b] = False
            in_tour[b][a] = False
            g.add_edge(a, b, distance(points, a, b))
            g.mark_edge(a, b, "done")
    length = tour_length(points, tour)
    t.set("tour", length)
    best = shortest_tour(points)
    t.set("shortest tour", best)
    t.note(f"The tree weighs at most the shortest tour ({best}), the matching at most half of it, so the tour, {length}, is "
           f"at most 1.5 times the shortest. Trying every order: ratio {decimal(length / best)}")


def run(input: dict, t: Tracer) -> None:
    problem = input["problem"]
    if problem == "vertex cover":
        vertex_cover(input, t)
    elif problem == "set cover":
        set_cover(input, t)
    else:
        christofides(input, t)
