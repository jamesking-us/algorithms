"""Josephus, Ackermann, balanced parentheses, word search, and five dynamic programs, each checked
against brute force, a closed form or a plainly different method."""

import io
import json
from functools import lru_cache
from itertools import combinations, product

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p6_recursion_dp import (
    ackermann_arguments,
    bitonic_values,
    boxes,
    circle,
    expression,
    letters_and_word,
    pairs,
    positive_values,
    zero_one_matrix,
)
from topics.dynamic_programming import (
    boolean_parenthesization,
    box_stacking,
    longest_bitonic_subsequence,
    maximal_square,
    partition_problem,
)
from topics.recursion import ackermann_function, balanced_parentheses, josephus_problem, word_search

seeds = st.integers(0, 2**32)


def trace(module, input: dict) -> list[dict]:
    out = io.StringIO()
    module.run(input, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def last_var(events: list[dict], name: str):
    values = [e["value"] for e in events if e["op"] == "var" and e["name"] == name]
    return values[-1] if values else None


# -- Josephus --------------------------------------------------------------------------


def josephus_by_list(n: int, k: int) -> tuple[int, list[int]]:
    """Survivor and order of removal with a plain Python list."""
    people = list(range(n))
    at = 0
    order = []
    while len(people) > 1:
        at = (at + k - 1) % len(people)
        order.append(people.pop(at))
    return people[0], order


@given(seed=seeds)
def test_josephus_simulation_and_recurrence_agree_with_a_list(seed):
    input = circle(Prng(seed))
    n, k = input["n"], input["k"]
    t = Tracer.none()
    removed = t.list("removed")
    survivor = josephus_problem.simulate(t.nodes("circle", "list"), n, k, removed)
    expected, order = josephus_by_list(n, k)
    assert survivor == expected
    assert removed.to_list() == order
    table = t.table("J", ["J(n)"], [str(m) for m in range(1, n + 1)])
    assert josephus_problem.josephus(table, t, n, k) == expected
    for m in range(1, n + 1):
        assert table.value(0, m - 1) == josephus_by_list(m, k)[0]


def test_josephus_every_second_person_has_a_closed_form():
    for n in range(1, 40):
        power = 1 << (n.bit_length() - 1)
        t = Tracer.none()
        assert josephus_problem.josephus(t.table("J", ["J"], [str(m) for m in range(n)]), t, n, 2) == 2 * (n - power)


# -- Ackermann -------------------------------------------------------------------------


def closed_form(m: int, n: int) -> int:
    return [n + 1, n + 2, 2 * n + 3, 2 ** (n + 3) - 3][m]


@lru_cache(maxsize=None)
def calls(m: int, n: int) -> int:
    """How many calls the definition makes, counted separately from the topic."""
    if m == 0:
        return 1
    if n == 0:
        return 1 + calls(m - 1, 1)
    return 1 + calls(m, n - 1) + calls(m - 1, closed_form(m, n - 1))


@given(seed=seeds)
def test_ackermann_matches_the_closed_forms_and_call_count(seed):
    input = ackermann_arguments(Prng(seed))
    m, n = input["m"], input["n"]
    events = trace(ackermann_function, input)
    assert last_var(events, "A") == closed_form(m, n)
    assert last_var(events, "calls") == calls(m, n)
    assert sum(1 for e in events if e["op"] == "call") == calls(m, n)
    # Every value written into the table is right for its cell.
    new = next(e for e in events if e["op"] == "grid.new")
    for e in events:
        if e["op"] == "grid.set":
            assert e["value"] == closed_form(e["r"], e["c"])
    assert new["cols"] >= n + 1


# -- Balanced parentheses --------------------------------------------------------------


def balanced_by_brute_force(n: int) -> list[str]:
    found = []
    for letters in product("()", repeat=2 * n):
        depth = 0
        for ch in letters:
            depth += 1 if ch == "(" else -1
            if depth < 0:
                break
        if depth == 0:
            found.append("".join(letters))
    return found


@given(seed=seeds)
def test_balanced_parentheses_match_brute_force_in_order(seed):
    input = pairs(Prng(seed))
    t = Tracer.none()
    found = balanced_parentheses.balanced_parentheses(input["n"], input.get("prune", True), t)
    assert found == balanced_by_brute_force(input["n"])


def test_pruning_never_reaches_a_dead_end():
    for n in range(1, 5):
        events = trace(balanced_parentheses, {"n": n})
        assert not any(e["op"] == "nodes.mark" and e["state"] == "rejected" for e in events)
        unpruned = trace(balanced_parentheses, {"n": n, "prune": False})
        rejected = sum(1 for e in unpruned if e["op"] == "nodes.mark" and e["state"] == "rejected")
        catalan = len(balanced_by_brute_force(n))
        assert rejected == len(list(combinations(range(2 * n), n))) - catalan


# -- Word search -----------------------------------------------------------------------


def word_present(grid: list[str], word: str) -> bool:
    """Breadth over sets of states: (cell, letters matched, cells used)."""
    rows, cols = len(grid), len(grid[0])
    states = {((r, c), frozenset([(r, c)])) for r in range(rows) for c in range(cols) if grid[r][c] == word[0]}
    for letter in word[1:]:
        following = set()
        for (r, c), used in states:
            for nr, nc in ((r - 1, c), (r + 1, c), (r, c - 1), (r, c + 1)):
                if 0 <= nr < rows and 0 <= nc < cols and (nr, nc) not in used and grid[nr][nc] == letter:
                    following.add(((nr, nc), used | {(nr, nc)}))
        states = following
    return bool(states)


@given(seed=seeds)
@settings(max_examples=300)
def test_word_search_agrees_with_a_breadth_first_check(seed):
    input = letters_and_word(Prng(seed))
    grid, word = input["grid"], input["word"]
    t = Tracer.none()
    rows = [t.text(f"row {r}", grid[r]) for r in range(len(grid))]
    path = word_search.WordSearch(rows, t.text("word", word), t).find()
    assert bool(path) == word_present(grid, word)
    if path:
        assert "".join(grid[r][c] for r, c in path) == word
        assert len(set(path)) == len(path)
        for (r1, c1), (r2, c2) in zip(path, path[1:]):
            assert abs(r1 - r2) + abs(c1 - c2) == 1


# -- Longest bitonic subsequence -------------------------------------------------------


def longest_bitonic_by_brute_force(values: list[int]) -> int:
    n = len(values)
    best = 0
    for mask in range(1, 1 << n):
        chosen = [values[i] for i in range(n) if mask >> i & 1]
        peak = chosen.index(max(chosen))
        rising = all(a < b for a, b in zip(chosen[: peak + 1], chosen[1 : peak + 1]))
        falling = all(a > b for a, b in zip(chosen[peak:], chosen[peak + 1 :]))
        if rising and falling:
            best = max(best, len(chosen))
    return best


@given(seed=seeds)
@settings(max_examples=150)
def test_longest_bitonic_subsequence_matches_brute_force(seed):
    values = bitonic_values(Prng(seed))["values"]
    t = Tracer.none()
    indices = longest_bitonic_subsequence.longest_bitonic_subsequence(t.array("a", values), t)
    assert len(indices) == longest_bitonic_by_brute_force(values)
    assert indices == sorted(set(indices))
    chosen = [values[i] for i in indices]
    peak = chosen.index(max(chosen))
    assert all(a < b for a, b in zip(chosen[:peak], chosen[1 : peak + 1]))
    assert all(a > b for a, b in zip(chosen[peak:], chosen[peak + 1 :]))


# -- Maximal square --------------------------------------------------------------------


def largest_square_by_brute_force(matrix: list[list[int]]) -> int:
    rows, cols = len(matrix), len(matrix[0])
    best = 0
    for r in range(rows):
        for c in range(cols):
            size = 1
            while r + size <= rows and c + size <= cols and all(
                matrix[i][j] == 1 for i in range(r, r + size) for j in range(c, c + size)
            ):
                best = max(best, size)
                size += 1
    return best


@given(seed=seeds)
def test_maximal_square_matches_brute_force(seed):
    matrix = zero_one_matrix(Prng(seed))["matrix"]["values"]
    t = Tracer.none()
    side, r, c = maximal_square.maximal_square(t.grid("matrix", {"values": matrix}), t)
    assert side == largest_square_by_brute_force(matrix)
    if side > 0:
        assert all(matrix[i][j] == 1 for i in range(r - side + 1, r + 1) for j in range(c - side + 1, c + 1))


# -- Partition problem -----------------------------------------------------------------


@given(seed=seeds)
def test_partition_matches_brute_force_and_splits_evenly(seed):
    values = positive_values(Prng(seed))["values"]
    possible = sum(values) % 2 == 0 and any(
        2 * sum(values[i] for i in range(len(values)) if mask >> i & 1) == sum(values) for mask in range(1 << len(values))
    )
    t = Tracer.none()
    first, second = t.list("first group"), t.list("second group")
    assert partition_problem.partition(t.array("values", values), first, second, t) == possible
    if possible:
        assert sum(first.to_list()) == sum(second.to_list())
        assert sorted(first.to_list() + second.to_list()) == sorted(values)


# -- Boolean parenthesization ----------------------------------------------------------


def all_results(operands: str, operators: str) -> list[bool]:
    """The value of every bracketing, by trying every operator as the last one applied."""
    if not operators:
        return [operands == "T"]
    found = []
    for k, op in enumerate(operators):
        for left in all_results(operands[: k + 1], operators[:k]):
            for right in all_results(operands[k + 1 :], operators[k + 1 :]):
                found.append({"&": left and right, "|": left or right, "^": left != right}[op])
    return found


@given(seed=seeds)
def test_boolean_parenthesization_counts_match_enumeration(seed):
    text = expression(Prng(seed))["expression"]
    t = Tracer.none()
    ways = boolean_parenthesization.count_true(t.text("expression", text), t)
    assert ways == all_results(text[0::2], text[1::2]).count(True)


# -- Box stacking ----------------------------------------------------------------------


def tallest_by_search(found: list[tuple[int, int, int, str]]) -> int:
    """Depth-first over every stack, starting from each rotation on the floor."""

    @lru_cache(maxsize=None)
    def tallest_on(i: int) -> int:
        h, w, d, _ = found[i]
        above = [tallest_on(j) for j, (_, w2, d2, _) in enumerate(found) if w2 < w and d2 < d]
        return h + max(above, default=0)

    return max(tallest_on(i) for i in range(len(found)))


@given(seed=seeds)
def test_box_stacking_matches_a_search_over_stacks(seed):
    input = boxes(Prng(seed))
    found = box_stacking.rotations(input["boxes"])
    events = trace(box_stacking, input)
    tallest = last_var(events, "tallest")
    assert tallest == tallest_by_search(found)
    t = Tracer.none()
    table = t.grid("boxes", {"values": [[h, w, d, None] for h, w, d, _ in found]})
    stack = box_stacking.box_stacking(table, t)
    assert sum(found[k][0] for k in stack) == tallest
    for lower, upper in zip(stack, stack[1:]):
        assert found[upper][1] < found[lower][1] and found[upper][2] < found[lower][2]
