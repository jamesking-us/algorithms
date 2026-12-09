"""Palindromic subsequences, common substrings, palindrome partitioning, word break, egg dropping,
the unbounded knapsack, minimum path sums and Catalan numbers, each checked against brute force,
plain recursion or a closed formula."""

import itertools
import math
from functools import lru_cache

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing import GENERATORS
from topics.dynamic_programming import (
    catalan_numbers,
    egg_dropping,
    longest_common_substring,
    longest_palindromic_subsequence,
    minimum_path_sum,
    palindrome_partitioning,
    unbounded_knapsack,
    word_break,
)


def is_subsequence(needle: str, haystack: str) -> bool:
    remaining = iter(haystack)
    return all(ch in remaining for ch in needle)


def is_palindrome(s: str) -> bool:
    return s == s[::-1]


# -- Longest palindromic subsequence -----------------------------------------------------


def longest_palindrome_by_brute_force(s: str) -> int:
    """Try every subsequence, longest first."""
    for size in range(len(s), 0, -1):
        for keep in itertools.combinations(range(len(s)), size):
            if is_palindrome("".join(s[k] for k in keep)):
                return size
    return 0


@given(st.text("ABC", max_size=11))
def test_longest_palindromic_subsequence(s):
    answer = longest_palindromic_subsequence.longest_palindromic_subsequence(s, Tracer.none())
    assert is_palindrome(answer)
    assert is_subsequence(answer, s)
    assert len(answer) == longest_palindrome_by_brute_force(s)


# -- Longest common substring ------------------------------------------------------------


@given(a=st.text("ABC", max_size=10), b=st.text("ABC", max_size=10))
def test_longest_common_substring(a, b):
    answer = longest_common_substring.longest_common_substring(a, b, Tracer.none())
    shared = [a[i:j] for i in range(len(a)) for j in range(i + 1, len(a) + 1) if a[i:j] in b]
    assert answer in a and answer in b
    assert len(answer) == max((len(piece) for piece in shared), default=0)


def test_longest_common_substring_keeps_the_first_of_a_tie():
    assert longest_common_substring.longest_common_substring("ABCXDEF", "DEFYABC", Tracer.none()) == "ABC"


# -- Palindrome partitioning -------------------------------------------------------------


def fewest_cuts_by_brute_force(s: str) -> int:
    """Try every set of cut positions."""
    best = len(s)
    for size in range(len(s)):
        for cuts in itertools.combinations(range(1, len(s)), size):
            bounds = [0, *cuts, len(s)]
            if all(is_palindrome(s[bounds[k] : bounds[k + 1]]) for k in range(len(bounds) - 1)):
                best = min(best, size)
    return best


@given(st.text("ABC", min_size=1, max_size=10))
def test_palindrome_partitioning(s):
    pieces = palindrome_partitioning.palindrome_partitioning(s, Tracer.none())
    assert "".join(pieces) == s
    assert all(piece and is_palindrome(piece) for piece in pieces)
    assert len(pieces) - 1 == fewest_cuts_by_brute_force(s)


# -- Word break --------------------------------------------------------------------------


def splits(s: str, words: list[str]) -> bool:
    """Plain recursion: does some dictionary word start the text, with the rest splittable too?"""

    @lru_cache(maxsize=None)
    def from_here(i: int) -> bool:
        return i == len(s) or any(s.startswith(word, i) and from_here(i + len(word)) for word in words)

    return from_here(0)


dictionaries = st.lists(st.text("ab", min_size=1, max_size=3), min_size=1, max_size=4, unique=True)


@given(s=st.text("ab", max_size=12), words=dictionaries)
def test_word_break(s, words):
    sentence = word_break.word_break(s, words, Tracer.none())
    if splits(s, words):
        assert sentence is not None
        assert "".join(sentence) == s
        assert all(word in words for word in sentence)
    else:
        assert sentence is None


# -- Egg dropping ------------------------------------------------------------------------


def fewest_drops_by_counting(eggs: int, floors: int) -> int:
    """Turn the question round: m drops and e eggs can settle sum of C(m, k) for k = 1..e floors."""
    drops = 0
    while sum(math.comb(drops, k) for k in range(1, eggs + 1)) < floors:
        drops += 1
    return drops


@given(eggs=st.integers(1, 5), floors=st.integers(0, 25))
def test_egg_dropping(eggs, floors):
    assert egg_dropping.egg_drop(eggs, floors, Tracer.none()) == fewest_drops_by_counting(eggs, floors)


def test_two_eggs_and_a_hundred_floors():
    assert egg_dropping.egg_drop(2, 100, Tracer.none()) == 14


# -- Unbounded knapsack ------------------------------------------------------------------


def most_value_by_brute_force(weights: list[int], values: list[int], capacity: int) -> int:
    """Try every number of copies of each item."""

    def best(k: int, room: int) -> int:
        if k == len(weights):
            return 0
        most = room // weights[k]
        return max(copies * values[k] + best(k + 1, room - copies * weights[k]) for copies in range(most + 1))

    return best(0, capacity)


def lists_of(n: int, low: int, high: int):
    return st.lists(st.integers(low, high), min_size=n, max_size=n)


items = st.integers(0, 4).flatmap(lambda n: st.tuples(lists_of(n, 1, 6), lists_of(n, 1, 20)))


@given(items=items, capacity=st.integers(0, 15))
def test_unbounded_knapsack(items, capacity):
    weights, values = items
    t = Tracer.none()
    taken = unbounded_knapsack.unbounded_knapsack(t.array("weights", weights), t.array("values", values), capacity, t)
    assert sum(weights[k] for k in taken) <= capacity
    assert sum(values[k] for k in taken) == most_value_by_brute_force(weights, values, capacity)


# -- Minimum path sum --------------------------------------------------------------------


def cheapest_by_brute_force(costs: list[list[int]]) -> int:
    """Try every order of the downward and rightward steps."""
    rows, cols = len(costs), len(costs[0])
    best = None
    for downs in itertools.combinations(range(rows + cols - 2), rows - 1):
        r = c = 0
        total = costs[0][0]
        for step in range(rows + cols - 2):
            if step in downs:
                r += 1
            else:
                c += 1
            total += costs[r][c]
        best = total if best is None else min(best, total)
    return best


grids = st.tuples(st.integers(1, 5), st.integers(1, 5)).flatmap(
    lambda shape: st.lists(lists_of(shape[1], 0, 9), min_size=shape[0], max_size=shape[0])
)


@given(grids)
def test_minimum_path_sum(costs):
    t = Tracer.none()
    cost = t.grid("cost", {"values": costs})
    path = minimum_path_sum.minimum_path_sum(cost, t)
    cols = len(costs[0])
    cells = [(cell // cols, cell % cols) for cell in path]
    assert cells[0] == (0, 0) and cells[-1] == (len(costs) - 1, cols - 1)
    assert all((r2 - r1, c2 - c1) in ((0, 1), (1, 0)) for (r1, c1), (r2, c2) in zip(cells, cells[1:]))
    assert sum(costs[r][c] for r, c in cells) == cheapest_by_brute_force(costs)


# -- Catalan numbers ---------------------------------------------------------------------


def matched(s: str) -> bool:
    depth = 0
    for ch in s:
        depth += 1 if ch == "(" else -1
        if depth < 0:
            return False
    return depth == 0


@given(st.integers(0, 15))
def test_catalan_numbers(n):
    assert catalan_numbers.catalan(n, 0, Tracer.none()) == math.comb(2 * n, n) // (n + 1)


@given(st.integers(0, 7))
def test_bracket_sequences_are_every_matching_sequence(pairs):
    every = sorted("".join(s) for s in itertools.product("()", repeat=2 * pairs) if matched("".join(s)))
    listed = catalan_numbers.bracket_sequences(pairs)
    assert sorted(listed) == every
    assert len(listed) == len(set(listed))


# -- The fuzz generators make inputs the topics accept -------------------------------------


@given(st.integers(0, 2**32))
def test_generated_inputs_run(seed):
    for topic in [
        "longest-palindromic-subsequence",
        "longest-common-substring",
        "palindrome-partitioning",
        "word-break",
        "egg-dropping",
        "unbounded-knapsack",
        "minimum-path-sum",
        "catalan-numbers",
    ]:
        data = GENERATORS[f"dynamic-programming/{topic}"](Prng(seed))
        module = globals()[topic.replace("-", "_")]
        module.run(data, Tracer.none())
