"""Weighted interval scheduling, interval partitioning, job sequencing, Needleman-Wunsch and
Smith-Waterman alignment, dynamic time warping, CYK parsing and shortest common supersequences,
each checked against brute force or a plain recursion."""

import itertools
from functools import cache

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing import GENERATORS
from topics.dynamic_programming import (
    cyk_parsing,
    dynamic_time_warping,
    interval_partitioning,
    job_sequencing,
    needleman_wunsch,
    shortest_common_supersequence,
    smith_waterman,
    weighted_interval_scheduling,
)


def overlap(s1: int, f1: int, s2: int, f2: int) -> bool:
    """Do [s1, f1) and [s2, f2) share a moment?"""
    return s1 < f2 and s2 < f1


@st.composite
def interval_lists(draw, max_size: int):
    starts = draw(st.lists(st.integers(0, 12), min_size=1, max_size=max_size))
    finishes = [start + draw(st.integers(1, 6)) for start in starts]
    return starts, finishes


# -- Weighted interval scheduling ---------------------------------------------------------


def best_value_by_brute_force(starts, finishes, values) -> int:
    """Try every set of jobs."""
    n = len(starts)
    best = 0
    for size in range(n + 1):
        for chosen in itertools.combinations(range(n), size):
            if all(not overlap(starts[i], finishes[i], starts[j], finishes[j])
                   for i, j in itertools.combinations(chosen, 2)):
                best = max(best, sum(values[k] for k in chosen))
    return best


@given(interval_lists(9), st.data())
def test_weighted_interval_scheduling(intervals, data):
    starts, finishes = intervals
    values = data.draw(st.lists(st.integers(1, 9), min_size=len(starts), max_size=len(starts)))
    chosen = weighted_interval_scheduling.schedule(starts, finishes, values, Tracer.none())
    assert len(set(chosen)) == len(chosen)
    for i, j in itertools.combinations(chosen, 2):
        assert not overlap(starts[i], finishes[i], starts[j], finishes[j])
    assert sum(values[k] for k in chosen) == best_value_by_brute_force(starts, finishes, values)


def test_equal_values_match_activity_selection():
    starts = [0, 1, 2, 3, 3, 5, 5, 6, 8, 8, 12]
    finishes = [6, 4, 14, 5, 9, 7, 9, 10, 11, 12, 16]
    chosen = weighted_interval_scheduling.schedule(starts, finishes, [1] * 11, Tracer.none())
    assert len(chosen) == 4


# -- Interval partitioning ----------------------------------------------------------------


@given(interval_lists(10))
def test_interval_partitioning(intervals):
    starts, finishes = intervals
    rooms = interval_partitioning.partition(starts, finishes, Tracer.none())
    n = len(starts)
    for i, j in itertools.combinations(range(n), 2):
        if rooms[i] == rooms[j]:
            assert not overlap(starts[i], finishes[i], starts[j], finishes[j])
    # No schedule can use fewer rooms than lectures meet at one moment, and this one uses no more.
    depth = max(sum(1 for k in range(n) if starts[k] <= moment < finishes[k]) for moment in starts)
    assert sorted(set(rooms)) == list(range(1, depth + 1))


# -- Job sequencing -----------------------------------------------------------------------


def feasible(deadlines: list[int]) -> bool:
    """Can unit jobs with these deadlines all be done? Only if, in deadline order, the k-th is due by k."""
    return all(deadline >= k + 1 for k, deadline in enumerate(sorted(deadlines)))


def best_profit_by_brute_force(deadlines, profits) -> int:
    n = len(deadlines)
    return max(
        sum(profits[k] for k in chosen)
        for size in range(n + 1)
        for chosen in itertools.combinations(range(n), size)
        if feasible([deadlines[k] for k in chosen])
    )


@given(st.lists(st.tuples(st.integers(1, 5), st.integers(1, 12)), min_size=1, max_size=8))
def test_job_sequencing(jobs):
    deadlines = [d for d, _ in jobs]
    profits = [p for _, p in jobs]
    done_in = job_sequencing.sequence(deadlines, profits, Tracer.none())
    assert len(done_in) == max(deadlines)
    done = [k for k in done_in if k != -1]
    assert len(set(done)) == len(done)
    for slot, k in enumerate(done_in, start=1):
        if k != -1:
            assert slot <= deadlines[k]
    assert sum(profits[k] for k in done) == best_profit_by_brute_force(deadlines, profits)


# -- Needleman-Wunsch and Smith-Waterman --------------------------------------------------


def alignment_score(top: str, bottom: str, match: int, mismatch: int, gap: int) -> int:
    assert len(top) == len(bottom)
    total = 0
    for x, y in zip(top, bottom):
        assert not (x == "-" and y == "-")
        total += gap if "-" in (x, y) else match if x == y else mismatch
    return total


def best_global_score(a: str, b: str, match: int, mismatch: int, gap: int) -> int:
    """The best alignment score, by recursion over the first column of the alignment."""

    @cache
    def best(i: int, j: int) -> int:
        if i == len(a):
            return gap * (len(b) - j)
        if j == len(b):
            return gap * (len(a) - i)
        return max(best(i + 1, j + 1) + (match if a[i] == b[j] else mismatch),
                   best(i + 1, j) + gap, best(i, j + 1) + gap)

    return best(0, 0)


scores = st.fixed_dictionaries({
    "match": st.integers(1, 3), "mismatch": st.integers(-3, -1), "gap": st.integers(-3, -1)})


@given(st.text("ACGT", max_size=7), st.text("ACGT", max_size=7), scores)
def test_needleman_wunsch(a, b, s):
    top, bottom = needleman_wunsch.needleman_wunsch(a, b, s["match"], s["mismatch"], s["gap"], Tracer.none())
    assert top.replace("-", "") == a
    assert bottom.replace("-", "") == b
    score = alignment_score(top, bottom, s["match"], s["mismatch"], s["gap"])
    assert score == best_global_score(a, b, s["match"], s["mismatch"], s["gap"])


@given(st.text("ACGT", max_size=6), st.text("ACGT", max_size=6), scores)
def test_smith_waterman(a, b, s):
    top, bottom = smith_waterman.smith_waterman(a, b, s["match"], s["mismatch"], s["gap"], Tracer.none())
    assert top.replace("-", "") in a
    assert bottom.replace("-", "") in b
    best = 0
    for i, k in itertools.combinations(range(len(a) + 1), 2):
        for j, m in itertools.combinations(range(len(b) + 1), 2):
            best = max(best, best_global_score(a[i:k], b[j:m], s["match"], s["mismatch"], s["gap"]))
    assert alignment_score(top, bottom, s["match"], s["mismatch"], s["gap"]) == best


def test_smith_waterman_finds_the_textbook_alignment():
    assert smith_waterman.smith_waterman("TGTTACGG", "GGTTGACTA", 3, -3, -2, Tracer.none()) == ("GTT-AC", "GTTGAC")


# -- Dynamic time warping -----------------------------------------------------------------


def warping_paths(n: int, m: int):
    """Every path from (0, 0) to (n - 1, m - 1) by steps right, down and diagonally."""
    if n == 1 and m == 1:
        yield [(0, 0)]
        return
    for di, dj in ((1, 1), (1, 0), (0, 1)):
        if n - di >= 1 and m - dj >= 1:
            for path in warping_paths(n - di, m - dj):
                yield path + [(n - 1, m - 1)]


@given(st.lists(st.integers(0, 9), min_size=1, max_size=5), st.lists(st.integers(0, 9), min_size=1, max_size=5))
def test_dynamic_time_warping(a, b):
    pairs = dynamic_time_warping.dynamic_time_warping(a, b, Tracer.none())
    assert pairs in list(warping_paths(len(a), len(b)))
    cost = sum(abs(a[i] - b[j]) for i, j in pairs)
    assert cost == min(sum(abs(a[i] - b[j]) for i, j in path) for path in warping_paths(len(a), len(b)))


# -- CYK parsing --------------------------------------------------------------------------


def derives_by_recursion(binary, unary, symbol: str, piece: str) -> bool:
    """Does `symbol` derive `piece`? Try every rule and every split, top down."""
    if len(piece) == 1:
        return [symbol, piece] in unary
    return any(
        head == symbol and derives_by_recursion(binary, unary, left, piece[:k])
        and derives_by_recursion(binary, unary, right, piece[k:])
        for head, left, right in binary
        for k in range(1, len(piece))
    )


@given(st.integers(0, 2**32))
def test_cyk_parsing(seed):
    data = GENERATORS["dynamic-programming/cyk-parsing"](Prng(seed))
    expected = derives_by_recursion(data["binary"], data["unary"], data["nonterminals"][0], data["sentence"])
    answer = cyk_parsing.cyk(data["nonterminals"], data["binary"], data["unary"], data["sentence"], Tracer.none())
    assert answer == expected


def test_cyk_parsing_balanced_strings():
    nonterminals = ["S", "T", "A", "B"]
    binary = [["S", "A", "T"], ["S", "A", "B"], ["T", "S", "B"]]
    unary = [["A", "a"], ["B", "b"]]
    for n in range(1, 8):
        for word in itertools.product("ab", repeat=n):
            sentence = "".join(word)
            k = n // 2
            expected = n % 2 == 0 and sentence == "a" * k + "b" * k
            assert cyk_parsing.cyk(nonterminals, binary, unary, sentence, Tracer.none()) == expected


# -- Shortest common supersequence --------------------------------------------------------


def is_subsequence(needle: str, haystack: str) -> bool:
    remaining = iter(haystack)
    return all(ch in remaining for ch in needle)


def shortest_by_search(a: str, b: str) -> int:
    """The length of a shortest common supersequence, by trying longer and longer strings."""
    alphabet = sorted(set(a + b))
    for size in range(max(len(a), len(b)), len(a) + len(b) + 1):
        for word in itertools.product(alphabet, repeat=size):
            s = "".join(word)
            if is_subsequence(a, s) and is_subsequence(b, s):
                return size
    return len(a) + len(b)


@given(st.text("ABC", max_size=4), st.text("ABC", max_size=4))
def test_shortest_common_supersequence(a, b):
    answer = shortest_common_supersequence.shortest_common_supersequence(a, b, Tracer.none())
    assert is_subsequence(a, answer)
    assert is_subsequence(b, answer)
    assert len(answer) == shortest_by_search(a, b)


# -- Generated inputs ---------------------------------------------------------------------


@given(st.integers(0, 2**32))
def test_generated_inputs_run(seed):
    for topic in [
        "weighted-interval-scheduling",
        "interval-partitioning",
        "job-sequencing",
        "needleman-wunsch",
        "smith-waterman",
        "dynamic-time-warping",
        "cyk-parsing",
        "shortest-common-supersequence",
    ]:
        data = GENERATORS[f"dynamic-programming/{topic}"](Prng(seed))
        module = globals()[topic.replace("-", "_")]
        module.run(data, Tracer.none())
