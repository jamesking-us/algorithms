"""Approximation algorithms, online algorithms, Karger's min cut, the alias method, Kahan summation, Shamir
secret sharing, bin packing and space-filling curves, each checked against brute force, the standard library
or the guarantee that defines it."""

import io
import itertools
import json
import math
from collections import Counter, OrderedDict
from pathlib import Path

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p10_classic import (
    alias_distribution,
    approximation_problem,
    bin_items,
    curve_query,
    kahan_terms,
    karger_graph,
    online_problem,
    shamir_scheme,
)
from topics.geometry import space_filling_curves as curves
from topics.graphs import approximation_algorithms as approx
from topics.graphs import karger_min_cut as karger
from topics.graphs import stoer_wagner_min_cut
from topics.mathematics import alias_method, kahan_summation, shamir_secret_sharing as shamir
from topics.optimization import bin_packing, online_algorithms as online

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
seeds = st.integers(0, 2**32 - 1)


def events(input: dict, module) -> list[dict]:
    out = io.StringIO()
    module.run(input, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def problem_of_kind(seed: int, kind: str) -> dict:
    prng = Prng(seed)
    while True:
        problem = approximation_problem(prng)
        if problem["problem"] == kind:
            return problem


# -- Approximation algorithms -------------------------------------------------------------------------


def is_cover(nodes, edges) -> bool:
    return all(u in nodes or v in nodes for u, v, _ in edges)


@given(seeds)
@settings(deadline=None)
def test_matching_cover_is_a_cover_at_most_twice_the_smallest(seed):
    problem = problem_of_kind(seed, "vertex cover")
    g = Tracer.none().graph("g", problem["graph"])
    cover = approx.matching_cover(g, Tracer.none())
    edges = g.edges()
    assert is_cover(set(cover), edges) and len(set(cover)) == len(cover)
    taken = [(cover[i], cover[i + 1]) for i in range(0, len(cover), 2)]
    assert all((u, v, 1) in edges or (v, u, 1) in edges for u, v in taken)  # the taken pairs are edges...
    smallest = next(size for size in range(g.size() + 1)
                    if any(is_cover(set(c), edges) for c in itertools.combinations(range(g.size()), size)))
    assert len(approx.smallest_cover(g.size(), edges)) == smallest
    assert len(taken) <= smallest <= len(cover) <= 2 * smallest  # ...and a matching, so they bound the optimum


@given(seeds)
@settings(deadline=None)
def test_greedy_set_cover_covers_everything_within_the_harmonic_bound(seed):
    problem = problem_of_kind(seed, "set cover")
    members = [[e - 1 for e in s["items"]] for s in problem["sets"]]
    elements = problem["elements"]
    t = Tracer.none()
    table = t.table("sets", [s["name"] for s in problem["sets"]], [str(e) for e in range(elements + 1)])
    chosen = approx.greedy_set_cover(table, members, elements, t)
    assert set().union(*(members[s] for s in chosen)) == set(range(elements))
    fewest = next(size for size in range(1, len(members) + 1)
                  if any(len(set().union(*(members[s] for s in c))) == elements
                         for c in itertools.combinations(range(len(members)), size)))
    assert len(approx.smallest_set_cover(members, elements)) == fewest
    largest = max(len(m) for m in members)
    assert len(chosen) <= sum(1 / k for k in range(1, largest + 1)) * fewest + 1e-9


@given(seeds)
@settings(deadline=None)
def test_christofides_tour_is_within_one_and_a_half_of_the_shortest(seed):
    points = problem_of_kind(seed, "christofides")["points"]
    n = len(points)
    tree = approx.spanning_tree(points)
    # Kruskal's tree, an independent reference, weighs the same.
    pairs = sorted((approx.distance(points, a, b), a, b) for a in range(n) for b in range(a + 1, n))
    group = list(range(n))
    kruskal = 0
    for d, a, b in pairs:
        if group[a] != group[b]:
            old = group[b]
            group = [group[a] if x == old else x for x in group]
            kruskal += d
    assert sum(approx.distance(points, a, b) for a, b in tree) == kruskal
    degree = Counter(p for edge in tree for p in edge)
    odd = [p for p in range(n) if degree[p] % 2 == 1]
    matching = approx.best_matching(points, odd)
    assert sorted(p for pair in matching for p in pair) == odd
    cheapest = min(sum(approx.distance(points, order[i], order[i + 1]) for i in range(0, len(order), 2))
                   for order in itertools.permutations(odd))
    assert sum(approx.distance(points, a, b) for a, b in matching) == cheapest
    links = tree + matching
    circuit = approx.euler_circuit(n, links)
    assert circuit[0] == circuit[-1] == 0
    walked = Counter(frozenset(pair) for pair in zip(circuit, circuit[1:]))
    assert walked == Counter(frozenset(link) for link in links)
    tour = list(dict.fromkeys(circuit))
    assert sorted(tour) == list(range(n))
    shortest = min(approx.tour_length(points, [0] + list(order)) for order in itertools.permutations(range(1, n)))
    assert approx.shortest_tour(points) == shortest
    assert 2 * approx.tour_length(points, tour) <= 3 * shortest


def test_approximation_inputs_show_what_their_titles_say():
    folder = CATALOG / "graphs/approximation-algorithms/inputs"
    notes = [e["text"] for e in events(json.loads((folder / "set-cover.json").read_text()), approx) if e["op"] == "note"]
    assert any("Greedy took 3 sets" in n and "finds 2" in n for n in notes)
    notes = [e["text"] for e in events(json.loads((folder / "tight.json").read_text()), approx) if e["op"] == "note"]
    assert notes[-1].endswith("The ratio is 2")


# -- Online algorithms --------------------------------------------------------------------------------


@given(st.integers(1, 60), st.integers(1, 200))
def test_break_even_rule_is_two_competitive(price, days):
    cost = online.break_even_cost(days, price)
    # Rent each day while that keeps the rent below the price, then buy.
    paid, owned = 0, False
    for day in range(days):
        if not owned:
            if paid + 1 < price:
                paid += 1
            else:
                paid += price
                owned = True
    assert cost == paid
    assert cost * price <= (2 * price - 1) * min(days, price)


@given(st.lists(st.integers(1, 1000), min_size=1, max_size=20, unique=True), st.data())  # scores are positive
def test_secretary_rule_hires_the_first_who_beats_the_watched(scores, data):
    skip = data.draw(st.integers(0, len(scores) - 1))
    hired = online.hire(scores, skip)
    bar = max(scores[:skip], default=-1)
    better = [i for i in range(skip, len(scores)) if scores[i] > bar]
    assert hired == (better[0] if better else len(scores) - 1)


@given(st.integers(2, 200))
def test_secretary_watches_n_over_e(n):
    assert int(n * approx_exp_minus_one()) == math.floor(n / math.e)


def approx_exp_minus_one() -> float:
    from algoviz import fmath

    return fmath.exp(-1.0)


def lru_faults(requests: str, frames: int) -> int:
    cache: OrderedDict = OrderedDict()
    faults = 0
    for page in requests:
        if page in cache:
            cache.move_to_end(page)
        else:
            faults += 1
            if len(cache) == frames:
                cache.popitem(last=False)
            cache[page] = True
    return faults


def fewest_faults(requests: str, frames: int) -> int:
    """The offline optimum by trying every choice of page to evict."""
    best = {frozenset(): 0}
    for page in requests:
        after: dict = {}
        for held, faults in best.items():
            if page in held:
                options = [(held, faults)]
            elif len(held) < frames:
                options = [(held | {page}, faults + 1)]
            else:
                options = [((held - {gone}) | {page}, faults + 1) for gone in held]
            for state, count in options:
                if state not in after or count < after[state]:
                    after[state] = count
        best = after
    return min(best.values())


@given(seeds)
@settings(deadline=None)
def test_paging_counts_match_lru_and_the_offline_optimum(seed):
    prng = Prng(seed)
    problem = online_problem(prng)
    while problem["problem"] != "paging":
        problem = online_problem(prng)
    frames = problem["frames"]
    requests = problem.get("requests") or online.adversary_requests(frames + 1, frames, problem["adversary"])
    trace = events(problem, online)
    counts = {e["name"]: e["value"] for e in trace if e["op"] == "var"}
    assert counts["LRU faults"] == lru_faults(requests, frames)
    assert counts["Belady faults"] == fewest_faults(requests, frames)
    assert counts["LRU faults"] <= frames * counts["Belady faults"]
    if "adversary" in problem:
        assert counts["LRU faults"] == len(requests)


# -- Karger's minimum cut -----------------------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_karger_runs_end_in_two_groups_and_never_beat_the_minimum(seed):
    problem = karger_graph(Prng(seed))
    g = Tracer.none().graph("g", problem["graph"])
    n = g.size()
    weights = {}
    for u, v, w in g.edges():
        weights[frozenset((u, v))] = w
    every = min(sum(w for e, w in weights.items() if len(e & set(side)) == 1)
                for size in range(1, n) for side in itertools.combinations(range(n), size))
    assert karger.true_minimum(g) == every
    reference, _ = stoer_wagner_min_cut.min_cut(Tracer.none().graph("h", problem["graph"]), Tracer.none())
    assert reference == every
    prng = Prng(problem["seed"])
    for _ in range(5):
        group = karger.contract(g, prng, Tracer.none())
        side = [group[u] == group[0] for u in range(n)]
        assert karger.cut_weight(g.edges(), side) >= every
        # Each group is joined by contracted edges, so a connected graph always ends with exactly two.
        reached = {0}
        frontier = [0]
        while frontier:
            u = frontier.pop()
            for a, b, _ in g.edges():
                for x, y in ((a, b), (b, a)):
                    if x == u and y not in reached:
                        reached.add(y)
                        frontier.append(y)
        if len(reached) == n:
            assert len(set(group)) == 2


def test_karger_ring_always_finds_a_minimum():
    problem = json.loads((CATALOG / "graphs/karger-min-cut/inputs/ring.json").read_text())
    trace = events(problem, karger)
    values = {e["name"]: e["value"] for e in trace if e["op"] == "var"}
    assert values["runs that found the minimum"] == problem["runs"]


# -- Alias method -------------------------------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_alias_table_holds_exactly_the_distribution(seed):
    problem = alias_distribution(Prng(seed))
    weights = problem["weights"]
    n, total = len(weights), sum(weights)
    t = Tracer.none()
    plane = t.plane("columns", {"x_min": 0, "x_max": n, "y_min": 0, "y_max": 2})
    own, alias, _, _ = alias_method.build(plane, problem["labels"], weights, t)
    assert all(0 <= own[i] <= total for i in range(n))
    assert all(alias[i] != -1 for i in range(n) if own[i] < total)
    # Every (column, coin) pair, counted: each outcome comes up exactly in proportion to its weight.
    counts = Counter()
    for column in range(n):
        counts[column] += own[column]
        if own[column] < total:
            counts[alias[column]] += total - own[column]
    assert [counts[i] for i in range(n)] == [w * n for w in weights]
    # Drawing through the table: each draw is one of the n * total equally likely pairs.
    prng = Prng(problem["seed"])
    for _ in range(50):
        outcome, column = alias_method.sample(own, alias, total, prng)
        assert outcome == column or outcome == alias[column]


@given(st.lists(st.integers(1, 20), min_size=1, max_size=8))
def test_linear_search_finds_the_outcome_whose_slice_holds_the_point(weights):
    class Fixed:
        def __init__(self, value):
            self.value = value

        def next_int(self, bound):
            return self.value

    for point in range(sum(weights)):
        outcome, steps = alias_method.linear_search(weights, Fixed(point))
        assert sum(weights[:outcome]) <= point < sum(weights[: outcome + 1])
        assert steps == outcome + 1


# -- Kahan summation ----------------------------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_kahan_and_the_other_sums_match_independent_references(seed):
    terms = kahan_terms(Prng(seed))["terms"]
    assert all(int(float(v)) == v for v in terms)  # the terms are doubles: only the sums are rounded
    errors = kahan_summation.summation(terms, Tracer.none())
    exact = sum(terms)
    naive = 0.0
    for v in terms:
        naive += float(v)
    assert errors[0] == int(naive) - exact
    smallest = 0.0
    for v in sorted(terms, key=abs):  # Python's sort is stable
        smallest += float(v)
    assert errors[1] == int(smallest) - exact
    assert errors[4] == int(math.fsum(float(v) for v in terms)) - exact  # fsum rounds the exact sum once
    # Kahan's bound: about two roundings of the sum of the sizes (a generous 4 here), plus O(n u^2) terms.
    size = sum(abs(v) for v in terms)
    assert abs(errors[3]) <= 4 * size / 2**53


def test_kahan_inputs_show_the_effects_in_their_titles():
    folder = CATALOG / "mathematics/kahan-summation/inputs"
    terms = json.loads((folder / "one-large-many-small.json").read_text())["terms"]
    errors = kahan_summation.summation(terms, Tracer.none())
    assert errors[0] == -(len(terms) - 1) and errors[3] == 0  # naive loses every small term, Kahan none
    terms = json.loads((folder / "alternating-signs.json").read_text())["terms"]
    errors = kahan_summation.summation(terms, Tracer.none())
    assert errors[3] != errors[4]


# -- Shamir secret sharing ----------------------------------------------------------------------------


def lagrange_at_zero(points: list[tuple[int, int]], p: int) -> int:
    total = 0
    for j, (xj, yj) in enumerate(points):
        term = yj
        for m, (xm, _) in enumerate(points):
            if m != j:
                term = term * (-xm) * pow(xj - xm, -1, p)
        total += term
    return total % p


@given(seeds)
@settings(deadline=None)
def test_shamir_rebuilds_from_k_shares_and_k_minus_one_say_nothing(seed):
    scheme = shamir_scheme(Prng(seed))
    p, k = scheme["prime"], scheme["k"]
    trace = events(scheme, shamir)
    dealt = {e["c"] + 1: e["value"] for e in trace if e["op"] == "grid.set" and e["id"] == "shares" and e["r"] == 0}
    received = dict(dealt)
    for x, y in scheme["corrupt"]:
        received[x] = y
    points = [(x, received[x]) for x in scheme["use"]]
    if len(points) >= k:
        rebuilt = shamir.shamir(scheme, Tracer.none())
        assert rebuilt == lagrange_at_zero(points[:k], p)
        changed = any(received[x] != dealt[x] for x in scheme["use"][:k])
        assert (rebuilt == scheme["secret"]) == (not changed)
    else:
        implied = [e["value"] for e in trace if e["op"] == "array.set"]
        assert sorted(implied) == list(range(p))  # every secret fits, each with a different unseen share


@given(st.integers(0, 10**6))
def test_shamir_check_value_is_fnv1a(secret):
    h = 0x811C9DC5
    for byte in str(secret).encode():
        h = ((h ^ byte) * 0x01000193) & 0xFFFFFFFF
    assert shamir.check_value(secret) == h & 0xFFFF


# -- Bin packing --------------------------------------------------------------------------------------


class Recorder:
    """Stands in for the drawing, and records where each item went."""

    def __init__(self, sizes: list[int]) -> None:
        self.items = Tracer.none().array("items", sizes)
        self.bins: list[list[int]] = []

    def open_bin(self, b: int) -> None:
        assert b == len(self.bins)
        self.bins.append([])

    def place(self, i: int, b: int, level: int, size: int) -> None:
        assert level == sum(self.bins[b])
        self.bins[b].append(size)


@given(seeds)
@settings(deadline=None)
def test_bin_packing_rules_are_valid_and_no_better_than_the_optimum(seed):
    problem = bin_items(Prng(seed))
    sizes, capacity = problem["items"], problem["capacity"]
    lower = math.ceil(sum(sizes) / capacity)
    best = bin_packing.fewest_bins(sizes, capacity)
    if len(sizes) <= 7:  # every assignment of items to bins
        best_brute = min(len(set(a)) for a in itertools.product(range(len(sizes)), repeat=len(sizes))
                         if all(sum(s for s, b in zip(sizes, a) if b == k) <= capacity for k in set(a)))
        assert best == best_brute
    counts = []
    for rule in bin_packing.RULES:
        ordered = bin_packing.in_order(rule, sizes)
        recorder = Recorder(ordered)
        count = bin_packing.pack(rule, ordered, capacity, recorder)
        assert count == len(recorder.bins) == bin_packing.pack(rule, ordered, capacity, None)
        assert all(sum(b) <= capacity for b in recorder.bins)
        assert sorted(s for b in recorder.bins for s in b) == sorted(sizes)
        assert lower <= best <= count
        counts.append(count)
    assert bin_packing.in_order("first fit decreasing", sizes) == sorted(sizes, reverse=True)
    assert counts[0] <= 2 * best  # next fit: any two neighbouring bins hold more than one bin's worth
    assert counts[1] <= 2 * best and counts[2] <= 2 * best


# -- Space-filling curves -----------------------------------------------------------------------------


@given(st.integers(1, 5), st.data())
def test_curves_number_every_cell_once_and_hilbert_steps_to_neighbours(order, data):
    n = 1 << order
    x = data.draw(st.integers(0, n - 1))
    y = data.draw(st.integers(0, n - 1))
    bits = "".join(f"{(y >> b) & 1}{(x >> b) & 1}" for b in range(order - 1, -1, -1))
    assert curves.z_index(x, y, order) == int(bits, 2)
    assert curves.z_cell(curves.z_index(x, y, order), order) == (x, y)
    d = curves.hilbert_index(x, y, order, None)
    assert curves.hilbert_cell(d, order) == (x, y)
    cells = [curves.hilbert_cell(i, order) for i in range(n * n)]
    assert len(set(cells)) == n * n
    assert all(abs(a[0] - b[0]) + abs(a[1] - b[1]) == 1 for a, b in zip(cells, cells[1:]))


@given(seeds)
@settings(deadline=None)
def test_query_ranges_cover_exactly_the_cells_of_the_rectangle(seed):
    problem = curve_query(Prng(seed))
    order = problem["order"]
    x1, y1, x2, y2 = problem["query"]
    inside = {(x, y) for x in range(x1, x2 + 1) for y in range(y1, y2 + 1)}
    trace = events(problem, curves)
    for name, cell in (("Z ranges", curves.z_cell), ("Hilbert ranges", curves.hilbert_cell)):
        texts = [e["value"] for e in trace if e["op"] == "seq.push_back" and e["id"] == name]
        covered = set()
        for text in texts:
            lo, _, hi = text.partition("-")
            covered |= {cell(d, order) for d in range(int(lo), int(hi or lo) + 1)}
        assert covered == inside
        # Ranges are maximal: none ends where the next begins.
        bounds = [tuple(int(v) for v in text.split("-")) for text in texts]
        assert all(a[-1] + 1 < b[0] for a, b in zip(bounds, bounds[1:]))
