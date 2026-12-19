"""A hash array mapped trie, a learned index, Hamming and Reed-Solomon codes, a lock-free queue and
stack, branch predictors, Fourier epicycles, a slime mould simulation and a bounding-volume hierarchy,
each checked against an independent model or against the properties that define it."""

import bisect
import cmath
import heapq
import io
import json
import math
from collections import Counter, deque
from pathlib import Path

from hypothesis import assume, given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p9_classic import (
    branch_program,
    circle_scene,
    hamming_word,
    hamt_operations,
    learned_index_script,
    lock_free_script,
    outline,
    polynomial_values,
    reed_solomon_block,
    small_dish,
)
from topics.geometry import ray_tracing_bvh as bvh
from topics.hashing import hash_array_mapped_trie as hamt
from topics.mathematics import fourier_epicycles, hamming_code, reed_solomon_code
from topics.searching import learned_index
from topics.simulation import slime_mould
from topics.systems import branch_predictor, lock_free_queue


def recording() -> tuple[Tracer, io.StringIO]:
    out = io.StringIO()
    return Tracer(out), out


def events(out: io.StringIO) -> list[dict]:
    return [json.loads(line) for line in out.getvalue().splitlines()]


CATALOG = Path(__file__).resolve().parents[3] / "catalog"
seeds = st.integers(0, 2**32 - 1)
bits = st.lists(st.integers(0, 1), min_size=4, max_size=4)


# -- Hash array mapped trie ---------------------------------------------------------------


def reachable(root) -> list:
    found = [root]
    for node in found:
        found.extend(node.children())
    return found


@given(seeds)
@settings(deadline=None)
def test_hamt_agrees_with_a_dictionary_in_every_version(seed):
    operations = hamt_operations(Prng(seed))["operations"]
    t, _ = recording()
    trie = hamt.Hamt(t)
    now: dict[str, int] = {}
    kept: list[dict[str, int]] = []
    for operation in operations:
        if operation[0] == "insert":
            before = len(trie.kind)
            trie.insert(operation[1], operation[2])
            now[operation[1]] = operation[2]
            # One leaf, at most one node per level of the path, and at most one collision node.
            assert len(trie.kind) - before <= hamt.LEVELS + 2
        elif operation[0] == "save":
            assert trie.save() == len(kept) + 1
            kept.append(dict(now))
        else:
            version = operation[2] if len(operation) > 2 else 0
            expected = now if version == 0 else kept[version - 1]
            assert trie.get(operation[1], version) == expected.get(operation[1])
    # Every version still holds exactly what it held when it was saved.
    for number, snapshot in enumerate(kept, start=1):
        for key in set(now) | set(snapshot):
            assert trie.get(key, number) == snapshot.get(key)
    for key in now:
        assert trie.get(key) == now[key]


@given(seeds)
@settings(deadline=None)
def test_hamt_bitmaps_count_the_children_and_freed_nodes_are_unreachable(seed):
    operations = hamt_operations(Prng(seed))["operations"]
    t, out = recording()
    trie = hamt.Hamt(t)
    for operation in operations:
        if operation[0] == "insert":
            trie.insert(operation[1], operation[2])
        elif operation[0] == "save":
            trie.save()
    live = set()
    for root in [trie.root] + trie.saved:
        for node in reachable(root):
            live.add(node.id)
            if trie.kind[node.id] == hamt.BRANCH:
                bitmap = trie.bitmap[node.id]
                assert bin(bitmap).count("1") == len(node.children())
                assert 0 <= bitmap < 2**hamt.FAN
            elif trie.kind[node.id] == hamt.LEAF:
                assert node.children() == []
            else:
                hashes = {hamt.short_hash(trie.key[entry.id]) for entry in node.children()}
                assert len(node.children()) >= 2 and len(hashes) == 1
    freed = {event["node"] for event in events(out) if event.get("op") == "nodes.free"}
    assert not freed & live
    assert freed | live == set(range(len(trie.kind)))  # nothing unreachable is left allocated


@given(st.text(alphabet="abcdefghijklmnopqrstuvwxyz", max_size=8))
def test_hamt_hash_is_fnv1a(text):
    h = 0x811C9DC5
    for byte in text.encode():
        h = ((h ^ byte) * 0x01000193) & 0xFFFFFFFF
    assert hamt.fnv1a(text) == h
    assert [hamt.slot_of(h & 255, level) for level in range(4)] == [(h >> shift) & 3 for shift in (0, 2, 4, 6)]


# -- Learned index ------------------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_learned_index_finds_what_binary_search_finds(seed):
    script = learned_index_script(Prng(seed))
    t, _ = recording()
    inserts = sum(1 for operation in script["operations"] if operation[0] == "insert")
    plane = t.plane("positions", script["plane"])
    index = learned_index.LearnedIndex(
        script["keys"], len(script["keys"]) + inserts, script["stages"], script["leaves"], plane, t
    )
    model = list(script["keys"])
    for operation in script["operations"]:
        if operation[0] == "lookup":
            key = operation[1]
            at = bisect.bisect_left(model, key)
            expected = at if at < len(model) and model[at] == key else -1
            answers = index.lookup(key)
            assert answers[0] == expected
            assert all(answer in (expected, -1) for answer in answers)
            if index.stale == index.slack:  # the bound covers every insert since the line was fitted
                assert answers[1] == expected
            if script["stages"] == 2:
                assert answers[2] == expected  # two stages are refitted on every insert
        elif operation[0] == "insert":
            bisect.insort(model, operation[1])
            index.insert(operation[1])
        elif operation[0] == "widen":
            index.widen()
        else:
            index.train()
        assert index.stored() == model


@given(seeds)
@settings(deadline=None)
def test_learned_index_error_bound_is_the_worst_miss_on_the_stored_keys(seed):
    script = learned_index_script(Prng(seed))
    keys = script["keys"]
    line = learned_index.fit(keys, 0, len(keys), len(keys))
    misses = [abs(i - learned_index.predict(line, key, len(keys))) for i, key in enumerate(keys)]
    assert line.error == max(misses)
    assert line.slope >= 0.0
    # Least squares: no nudge to the slope or the intercept gives a smaller sum of squared errors.
    def loss(slope: float, intercept: float) -> float:
        return sum((slope * key + intercept - i) ** 2 for i, key in enumerate(keys))

    best = loss(line.slope, line.intercept)
    scale = 1.0 / (1 + max(keys))
    for ds, di in ((scale, 0.0), (-scale, 0.0), (0.0, 0.5), (0.0, -0.5)):
        assert loss(line.slope + ds, line.intercept + di) >= best - 1e-6 * (1.0 + best)


# -- Hamming code -------------------------------------------------------------------------


def hamming_reference(data: list[int], extended: bool) -> list[int]:
    """The codeword from the parity equations written out, positions 1 to 7 (and 8)."""
    d1, d2, d3, d4 = data
    word = [d1 ^ d2 ^ d4, d1 ^ d3 ^ d4, d1, d2 ^ d3 ^ d4, d2, d3, d4]
    if extended:
        word.append(sum(word) % 2)
    return word


def all_words() -> list[list[int]]:
    return [[n >> 3 & 1, n >> 2 & 1, n >> 1 & 1, n & 1] for n in range(16)]


@given(seeds)
@settings(deadline=None)
def test_hamming_decodes_to_the_nearest_codeword(seed):
    word = hamming_word(Prng(seed))
    t, _ = recording()
    code = hamming_code.Hamming(word["extended"], t)
    sent = code.encode(word["data"])
    assert sent == hamming_reference(word["data"], word["extended"])
    code.transmit(word["flips"])
    received = list(sent)
    for position in word["flips"]:
        received[position - 1] ^= 1
    decoded = code.decode()
    distances = sorted(
        (sum(a != b for a, b in zip(hamming_reference(data, word["extended"]), received)), data) for data in all_words()
    )
    nearest, data = distances[0]
    if word["extended"]:
        # Distance 4: a word is within one flip of a single codeword, or two flips from several.
        assert nearest <= 2
        assert decoded == (data if nearest <= 1 else None)
    else:
        # A perfect code: every word of seven bits is within one flip of exactly one codeword.
        assert nearest <= 1 and distances[1][0] > 1
        assert decoded == data
    if len(word["flips"]) <= 1:
        assert decoded == word["data"]
    if len(word["flips"]) == 2:
        assert decoded is None if word["extended"] else decoded != word["data"]


@given(bits, st.integers(1, 7))
def test_hamming_syndrome_is_the_position_of_a_single_flip(data, position):
    t, out = recording()
    code = hamming_code.Hamming(False, t)
    code.encode(data)
    code.transmit([position])
    assert code.decode() == data
    syndromes = [event["value"] for event in events(out) if event.get("op") == "var" and event["name"] == "syndrome"]
    assert syndromes == [position]


# -- Reed-Solomon code --------------------------------------------------------------------


def solve_polynomial(prime: int, xs: list[int], ys: list[int]) -> list[int]:
    """The coefficients of the polynomial of degree below len(xs) through the points, by elimination."""
    k = len(xs)
    rows = [[pow(x, j, prime) for j in range(k)] + [y] for x, y in zip(xs, ys)]
    for col in range(k):
        pivot = next(r for r in range(col, k) if rows[r][col] != 0)
        rows[col], rows[pivot] = rows[pivot], rows[col]
        scale = pow(rows[col][col], -1, prime)
        rows[col] = [v * scale % prime for v in rows[col]]
        for r in range(k):
            if r != col and rows[r][col] != 0:
                factor = rows[r][col]
                rows[r] = [(v - factor * w) % prime for v, w in zip(rows[r], rows[col])]
    return [rows[j][k] for j in range(k)]


@given(seeds)
@settings(deadline=None)
def test_reed_solomon_agrees_with_solving_for_the_polynomial(seed):
    block = reed_solomon_block(Prng(seed))
    prime, data, n, erased = block["prime"], block["data"], block["n"], block["erased"]
    k = len(data)
    t, _ = recording()
    code = reed_solomon_code.ReedSolomon(prime, k, n, t)
    sent = code.encode(data)
    assert sent == polynomial_values(prime, data, n)
    assert sent[:k] == data
    code.transmit(erased, block["corrupted"])
    received = list(sent)
    for x, value in block["corrupted"]:
        assert value != sent[x] and x not in erased
        received[x] = value
    status, decoded = code.decode(erased)
    survivors = [x for x in range(n) if x not in erased]
    if len(survivors) < k:
        assert (status, decoded) == ("too few", [])
        return
    coefficients = solve_polynomial(prime, survivors[:k], [received[x] for x in survivors[:k]])

    def value_at(x: int) -> int:
        return sum(c * pow(x, j, prime) for j, c in enumerate(coefficients)) % prime

    assert decoded == [value_at(x) for x in range(k)]
    consistent = all(value_at(x) == received[x] for x in survivors[k:])
    assert status == ("ok" if consistent else "inconsistent")
    if not block["corrupted"]:
        assert status == "ok" and decoded == data
    if len(block["corrupted"]) == 1:
        # One wrong symbol never passes unnoticed while a spare symbol is left, and always spoils the data otherwise.
        assert status == "inconsistent" if len(survivors) > k else decoded != data


@given(st.sampled_from([7, 11, 13, 17, 19, 23, 101]), st.data())
def test_modular_inverse(prime, draw):
    a = draw.draw(st.integers(1, prime - 1))
    assert reed_solomon_code.inverse(a, prime) == pow(a, -1, prime)


# -- Lock-free queue and stack ------------------------------------------------------------


def added(script: dict) -> list[int]:
    return [op[1] for ops in script["threads"] for op in ops if len(op) > 1]


@given(seeds)
@settings(deadline=None)
def test_one_thread_alone_behaves_like_a_plain_queue_or_stack(seed):
    script = lock_free_script(Prng(seed))
    ops = [op for thread in script["threads"] for op in thread]
    t, _ = recording()
    if script["structure"] == "queue":
        machine = lock_free_queue.MichaelScottQueue(script["initial"], [ops], t)
        model = deque(script["initial"])
        take = model.popleft
        put = model.append
    else:
        machine = lock_free_queue.TreiberStack(script["initial"], [ops], script["versioned"], t)
        model = deque(script["initial"])  # the top comes first
        take = model.popleft
        put = model.appendleft
    machine.simulate(script["schedule"].replace("1", "0").replace("2", "0"))
    taken = []
    for op in ops:
        if len(op) > 1:
            put(op[1])
        elif model:
            taken.append(take())
    assert machine.results == taken
    assert machine.contents() == list(model)
    assert machine.failed == 0


@given(seeds)
@settings(deadline=None)
def test_queue_loses_nothing_and_keeps_first_in_first_out_under_any_schedule(seed):
    script = lock_free_script(Prng(seed))
    if script["structure"] != "queue":
        return
    t, _ = recording()
    queue = lock_free_queue.MichaelScottQueue(script["initial"], script["threads"], t)
    queue.simulate(script["schedule"])
    assert all(thread.finished() for thread in queue.threads)
    order = queue.results + queue.contents()  # the order the values went in, as the queue saw it
    assert Counter(order) == Counter(script["initial"] + added(script))
    assert order[: len(script["initial"])] == script["initial"]
    for ops in script["threads"]:
        mine = [op[1] for op in ops if len(op) > 1]
        assert [value for value in order if value in mine] == mine
    # The tail is the last node or the one before it, and has caught up once every thread is done.
    assert queue.tail.next is None


@given(seeds)
@settings(deadline=None)
def test_versioned_stack_loses_nothing_under_any_schedule(seed):
    script = lock_free_script(Prng(seed))
    if script["structure"] != "stack":
        return
    t, _ = recording()
    stack = lock_free_queue.TreiberStack(script["initial"], script["threads"], True, t)
    stack.simulate(script["schedule"])
    assert all(thread.finished() for thread in stack.threads)
    assert not stack.corrupt()
    assert Counter(stack.results + stack.contents()) == Counter(script["initial"] + added(script))


@given(st.lists(st.integers(1, 99), min_size=3, max_size=3, unique=True), st.integers(100, 199))
def test_aba_corrupts_the_stack_unless_versions_are_compared(values, pushed):
    threads = [[["pop"]], [["pop"], ["pop"], ["push", pushed]]]
    schedule = "00111111110"  # T0 reads top and its next, T1 pops twice and pushes, T0 swaps
    t, _ = recording()
    plain = lock_free_queue.TreiberStack(values, threads, False, t)
    plain.simulate(schedule)
    assert plain.corrupt() and plain.failed == 0
    t, _ = recording()
    versioned = lock_free_queue.TreiberStack(values, threads, True, t)
    versioned.simulate(schedule)
    assert not versioned.corrupt() and versioned.failed == 1
    assert Counter(versioned.results + versioned.contents()) == Counter(values + [pushed])
    assert versioned.contents() == [values[2]]


# -- Branch predictors --------------------------------------------------------------------


def predictor_reference(trace: list[tuple[int, bool]]) -> list[int]:
    """Wrong guesses of the four predictors, each kept in its own dictionary."""
    last: dict[int, bool] = {}
    counters: dict[int, int] = {}
    by_history: dict[tuple[bool, bool], int] = {}
    history = (False, False)
    wrong = [0, 0, 0, 0]
    for pc, taken in trace:
        entry = pc % 4
        guesses = [True, last.get(entry, False), counters.get(entry, 1) >= 2, by_history.get(history, 1) >= 2]
        for row, guess in enumerate(guesses):
            wrong[row] += guess != taken
        last[entry] = taken
        counters[entry] = min(3, max(0, counters.get(entry, 1) + (1 if taken else -1)))
        by_history[history] = min(3, max(0, by_history.get(history, 1) + (1 if taken else -1)))
        history = (history[1], taken)
    return wrong


@given(seeds)
@settings(deadline=None)
def test_predictors_agree_with_a_reference(seed):
    program = branch_program(Prng(seed))
    trace = branch_predictor.branch_trace(program["branches"], program["rounds"], Prng(program["seed"]))
    assert len(trace) == program["rounds"] * len(program["branches"])
    for i, (pc, taken) in enumerate(trace):
        branch = program["branches"][i % len(program["branches"])]
        assert pc == branch["pc"]
        if "pattern" in branch:
            round_number = i // len(program["branches"])
            assert taken == (branch["pattern"][round_number % len(branch["pattern"])] == "T")
    t, out = recording()
    branch_predictor.run(program, t)
    wrong = predictor_reference(trace)
    table = [[0] * 5 for _ in range(4)]
    last_point = {}
    for event in events(out):
        if event.get("op") == "grid.set":
            table[event["r"]][event["c"]] = event["value"]
        elif event.get("op") == "plot.add":
            last_point[event["series"]] = (event["x"], event["y"])
    assert [row[4] for row in table] == wrong
    for row, name in enumerate(branch_predictor.NAMES):
        x, y = last_point[name]
        assert x == len(trace) and math.isclose(y, 100.0 * (len(trace) - wrong[row]) / len(trace))


@given(st.integers(3, 9), st.integers(1, 12))
def test_a_loop_costs_one_bit_two_misses_a_time_and_two_bits_one(trips, loops):
    trace = [(6, i % trips != trips - 1) for i in range(trips * loops)]
    wrong = predictor_reference(trace)
    t, _ = recording()
    predictors = branch_predictor.Predictors(t.table("predictors", branch_predictor.NAMES, ["0", "1", "2", "3", "misses"]))
    for pc, taken in trace:
        predictors.branch(pc, taken)
    assert predictors.misses == wrong
    assert wrong[0] == loops  # always-taken is wrong only at each exit
    assert wrong[1] == 2 * loops  # the exit, and the first trip of the next loop
    assert wrong[2] == loops + 1  # one warming up, then only the exits
    assert wrong[2] <= wrong[1]


# -- Fourier epicycles --------------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_epicycles_are_the_discrete_fourier_transform(seed):
    shape = outline(Prng(seed))
    xs = [float(p[0]) for p in shape["points"]]
    ys = [float(p[1]) for p in shape["points"]]
    n = len(xs)
    epicycles = fourier_epicycles.Epicycles(xs, ys)
    for k in range(n):
        c = sum(complex(xs[j], ys[j]) * cmath.exp(-2j * cmath.pi * k * j / n) for j in range(n)) / n
        assert abs(complex(epicycles.re[k], epicycles.im[k]) - c) < 1e-9
    assert sorted(epicycles.order) == list(range(1, n))
    sizes = [epicycles.size2(k) for k in epicycles.order]
    assert sizes == sorted(sizes, reverse=True)
    # All the circles together pass through every point of the outline, at its own moment.
    for j in range(n):
        joints = epicycles.chain(n - 1, j, n)
        assert len(joints) == n
        assert abs(joints[-1][0] - xs[j]) < 1e-8 and abs(joints[-1][1] - ys[j]) < 1e-8
    assert epicycles.error(n - 1) < 1e-8


@given(seeds)
@settings(deadline=None)
def test_each_circle_added_brings_the_pen_closer(seed):
    shape = outline(Prng(seed))
    xs = [float(p[0]) for p in shape["points"]]
    ys = [float(p[1]) for p in shape["points"]]
    epicycles = fourier_epicycles.Epicycles(xs, ys)
    errors = [epicycles.error(circles) for circles in range(len(xs))]
    for circles in range(len(xs)):
        # Parseval: the squared error is the sum of the squared radii of the circles left out.
        left_out = sum(epicycles.size2(k) for k in epicycles.order[circles:])
        assert math.isclose(errors[circles] ** 2, left_out, rel_tol=1e-6, abs_tol=1e-6)
        if circles > 0:
            assert errors[circles] <= errors[circles - 1] + 1e-9


@given(st.one_of(st.just(0.0), st.floats(1e-6, 1e6)))
def test_square_root(value):
    assert math.isclose(fourier_epicycles.square_root(value), math.sqrt(value), rel_tol=1e-12, abs_tol=1e-12)


@given(st.floats(0.0, 999.0))
def test_two_places(value):
    assert fourier_epicycles.two_places(value) == f"{math.floor(value * 100.0 + 0.5) / 100.0:.2f}"


# -- Slime mould --------------------------------------------------------------------------


def colony_of(dish: dict) -> slime_mould.Colony:
    return slime_mould.Colony(dish["size"], dish["agents"], dish["reach"], dish["spread"], dish["turn"], dish["deposit"],
                              dish["decay"], dish["sensing"], Prng(dish["seed"]))


@given(seeds)
@settings(deadline=None)
def test_slime_trail_spreads_and_fades_as_a_padded_average_says(seed):
    dish = small_dish(Prng(seed))
    n = dish["size"]
    colony = colony_of(dish)
    for _ in range(dish["steps"]):
        before = sum(map(sum, colony.trail))
        places = list(zip(colony.x, colony.y))
        colony.step(dish["food"], dish["food_amount"])
        moved = sum(1 for old, new in zip(places, zip(colony.x, colony.y)) if old != new)
        for x, y, heading in zip(colony.x, colony.y, colony.heading):
            assert 0.0 <= x < n and 0.0 <= y < n and 0 <= heading < slime_mould.HEADINGS
        for (x0, y0), (x1, y1) in zip(places, zip(colony.x, colony.y)):
            assert math.isclose(math.hypot(x1 - x0, y1 - y0), 1.0, abs_tol=1e-9) or (x0, y0) == (x1, y1)
        # Spreading only moves trail about and loses some over the edge; fading scales it.
        put_in = before + moved * dish["deposit"] + len(dish["food"]) * dish["food_amount"]
        after = sum(map(sum, colony.trail))
        assert all(value >= 0.0 for row in colony.trail for value in row)
        assert after <= dish["decay"] * put_in + 1e-9
        assert after >= dish["decay"] * put_in * 4.0 / 9.0 - 1e-9  # a corner cell keeps four ninths
    # One more spreading, checked cell by cell against an average over a grid padded with zeros.
    padded = [[0.0] * (n + 2)] + [[0.0] + row + [0.0] for row in colony.trail] + [[0.0] * (n + 2)]
    expected = [[dish["decay"] * sum(padded[r + a][c + b] for a in range(3) for b in range(3)) / 9.0 for c in range(n)]
                for r in range(n)]
    blurred = colony.blurred()
    for r in range(n):
        for c in range(n):
            assert math.isclose(blurred[r][c], expected[r][c], rel_tol=1e-12, abs_tol=1e-12)


@given(seeds)
@settings(deadline=None)
def test_slime_concentration_is_the_share_of_the_strongest_tenth(seed):
    dish = small_dish(Prng(seed))
    colony = colony_of(dish)
    for _ in range(dish["steps"]):
        colony.step(dish["food"], dish["food_amount"])
    values = [value for row in colony.trail for value in row]
    total = sum(values)
    share = colony.concentration()
    if total == 0.0:
        assert share == 0.0
        return
    top = heapq.nlargest(len(values) // 10, values)
    assert math.isclose(share, 100.0 * sum(top) / total, rel_tol=1e-9)
    assert 100.0 * (len(values) // 10) / len(values) - 1e-9 <= share <= 100.0 + 1e-9


@given(st.integers(1, 2), st.integers(1, 3), st.integers(5, 14))
def test_an_agent_alone_walks_straight_ahead_of_its_own_trail(spread, turn, steps):
    colony = slime_mould.Colony(20, 1, 3.0, spread, turn, 5.0, 0.5, True, Prng(1))
    colony.x[0], colony.y[0], colony.heading[0] = 2.5, 10.5, 0
    for _ in range(steps):
        colony.step([], 0.0)
    # Its trail spreads one cell a step and it moves one cell a step, so sensors three cells out and at most
    # 45 degrees to the side always read zero.
    assert colony.heading[0] == 0
    assert math.isclose(colony.x[0], 2.5 + steps) and colony.y[0] == 10.5


def test_sensing_is_what_gathers_the_trail_into_paths():
    shares = {}
    for name in ("network", "blind"):
        dish = json.loads((CATALOG / "simulation/slime-mould/inputs" / f"{name}.json").read_text())
        colony = colony_of(dish)
        for _ in range(dish["steps"]):
            colony.step(dish["food"], dish["food_amount"])
        shares[name] = colony.concentration()
    assert shares["network"] > shares["blind"] + 25.0


# -- ray tracing with a bounding-volume hierarchy ------------------------------------------------------


def hierarchy_of(scene: dict) -> bvh.Hierarchy:
    t = Tracer.none()
    circles = [[float(v) for v in circle] for circle in scene["circles"]]
    return bvh.Hierarchy(circles, scene["split"], t.plane("scene", scene["plane"]), t)


def rays_of(scene: dict) -> list[tuple[float, float, float, float]]:
    ox, oy = scene["eye"]
    (sx0, sy0), (sx1, sy1) = scene["screen"]
    n = scene["rays"]
    return [(float(ox), float(oy), sx0 + (sx1 - sx0) * k / (n - 1) - ox, sy0 + (sy1 - sy0) * k / (n - 1) - oy)
            for k in range(n)]


def nearest_by_geometry(circles, ox, oy, dx, dy):
    """The first hit found the long way: drop a perpendicular from each centre onto the ray's line. Returns
    (circle, distance in units of the direction's length, how close any circle came to merely grazing)."""
    length = math.hypot(dx, dy)
    ux, uy = dx / length, dy / length
    best, best_t, margin = -1, math.inf, math.inf
    for i, (cx, cy, r) in enumerate(circles):
        foot = (cx - ox) * ux + (cy - oy) * uy  # the point of the line nearest the centre, as a distance from the eye
        off = abs((cx - ox) * uy - (cy - oy) * ux)  # how far the centre is from the line
        margin = min(margin, abs(off - r))
        if off > r:
            continue
        half = math.sqrt(r * r - off * off)
        for distance in (foot - half, foot + half):
            if distance >= 0.0:
                if distance / length < best_t:
                    best, best_t = i, distance / length
                break
    return best, best_t, margin


@given(seeds)
def test_the_hierarchy_finds_the_same_first_hit_as_testing_every_circle(seed):
    scene = circle_scene(Prng(seed))
    hierarchy = hierarchy_of(scene)
    for ox, oy, dx, dy in rays_of(scene):
        expected, expected_t, margin = nearest_by_geometry(hierarchy.circles, ox, oy, dx, dy)
        assume(margin > 1e-6)  # a ray that only grazes a circle may round either way
        circle, distance = hierarchy.trace(ox, oy, dx, dy, False)
        if expected < 0:
            assert circle == -1 and distance == -1.0
        else:
            assert math.isclose(distance, expected_t, rel_tol=1e-9, abs_tol=1e-9)
            cx, cy, r = hierarchy.circles[circle]  # the hit point is on the circle it names
            assert math.isclose(math.hypot(ox + dx * distance - cx, oy + dy * distance - cy), r, abs_tol=1e-6)


@given(seeds)
def test_every_box_holds_what_is_below_it_and_every_circle_has_one_leaf(seed):
    scene = circle_scene(Prng(seed))
    hierarchy = hierarchy_of(scene)
    n = len(hierarchy.circles)
    assert len(hierarchy.handle) == 2 * n - 1  # a binary tree with n leaves
    assert sorted(c for c in hierarchy.leaf if c >= 0) == list(range(n))

    def check(node, level) -> tuple[list[int], int]:
        x0, y0, x1, y1 = hierarchy.box[node.id]
        children = node.children()
        if not children:
            members, deepest = [hierarchy.leaf[node.id]], level
        else:
            assert len(children) == 2 and hierarchy.leaf[node.id] == -1
            members, deepest = [], level
            for child in children:
                a0, b0, a1, b1 = hierarchy.box[child.id]
                assert x0 <= a0 and y0 <= b0 and a1 <= x1 and b1 <= y1
                below, depth = check(child, level + 1)
                members += below
                deepest = max(deepest, depth)
        # The box is the smallest one round its circles.
        assert x0 == min(hierarchy.circles[i][0] - hierarchy.circles[i][2] for i in members)
        assert y1 == max(hierarchy.circles[i][1] + hierarchy.circles[i][2] for i in members)
        return members, deepest

    members, deepest = check(hierarchy.root, 1)
    assert sorted(members) == list(range(n))
    assert deepest == hierarchy.depth <= n
    if scene["split"] == "median":
        assert hierarchy.depth == (n - 1).bit_length() + 1  # halving gives the shallowest tree there is


@given(seeds)
def test_a_ray_never_costs_more_than_every_box_and_every_circle(seed):
    scene = circle_scene(Prng(seed))
    hierarchy = hierarchy_of(scene)
    n = len(hierarchy.circles)
    for ox, oy, dx, dy in rays_of(scene):
        boxes, tested = hierarchy.box_tests, hierarchy.circle_tests
        circle, _ = hierarchy.trace(ox, oy, dx, dy, False)
        assert 1 <= hierarchy.box_tests - boxes <= 2 * n - 1
        assert hierarchy.circle_tests - tested <= n
        if hierarchy.circle_tests == tested:
            assert circle == -1  # nothing is hit without being tested


@given(st.integers(-20, 20), st.integers(-20, 20), st.integers(1, 20), st.integers(1, 20),
       st.integers(-30, 30), st.integers(-30, 30), st.integers(-9, 9), st.integers(-9, 9))
def test_the_slab_test_agrees_with_walking_along_the_ray(x0, y0, w, h, ox, oy, dx, dy):
    assume(dx != 0 or dy != 0)
    box = [float(x0), float(y0), float(x0 + w), float(y0 + h)]
    entry = bvh.enters_box(box, float(ox), float(oy), float(dx), float(dy))
    # With whole numbers this small, a ray that meets the box does so within 60 lengths of its direction.
    # Walking it in steps of 1/64 finds the box unless the ray only clips a corner, and never finds it falsely.
    inside = [k / 64.0 for k in range(60 * 64 + 1)
              if x0 <= ox + dx * k / 64.0 <= x0 + w and y0 <= oy + dy * k / 64.0 <= y0 + h]
    if entry < 0.0:
        assert not inside
    else:
        px, py = ox + dx * entry, oy + dy * entry
        assert x0 - 1e-9 <= px <= x0 + w + 1e-9 and y0 - 1e-9 <= py <= y0 + h + 1e-9
        if inside:
            assert entry <= inside[0] + 1e-12 and inside[0] - entry < 1 / 64.0 + 1e-12


@given(st.one_of(st.just(0.0), st.floats(1e-6, 1e6)))
def test_bvh_square_root_agrees_with_the_library(value):
    assert math.isclose(bvh.square_root(value), math.sqrt(value), rel_tol=1e-12)


def test_the_midpoint_tree_is_deeper_yet_cheaper_on_the_bunched_scene():
    cost = {}
    for name in ("bunched-median", "bunched-midpoint"):
        scene = json.loads((CATALOG / "geometry/ray-tracing-bvh/inputs" / f"{name}.json").read_text())
        hierarchy = hierarchy_of(scene)
        for ox, oy, dx, dy in rays_of(scene):
            hierarchy.trace(ox, oy, dx, dy, False)
        cost[name] = (hierarchy.depth, hierarchy.box_tests + hierarchy.circle_tests)
    assert cost["bunched-midpoint"][0] > cost["bunched-median"][0]
    assert cost["bunched-midpoint"][1] < cost["bunched-median"][1] < 12 * 12
