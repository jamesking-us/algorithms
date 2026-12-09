"""Dynamic programming topics checked against independent reference implementations."""

from functools import lru_cache

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.dynamic_programming import longest_common_subsequence as lcs


def is_subsequence(needle: str, haystack: str) -> bool:
    remaining = iter(haystack)
    return all(ch in remaining for ch in needle)


def reference_lcs_length(a: str, b: str) -> int:
    """Top-down recursion on suffixes, the mirror image of the table on prefixes."""

    @lru_cache(maxsize=None)
    def best(i: int, j: int) -> int:
        if i == len(a) or j == len(b):
            return 0
        if a[i] == b[j]:
            return 1 + best(i + 1, j + 1)
        return max(best(i + 1, j), best(i, j + 1))

    return best(0, 0)


@given(a=st.text("ABCD", max_size=12), b=st.text("ABCD", max_size=12))
def test_longest_common_subsequence(a, b):
    answer = lcs.longest_common_subsequence(a, b, Tracer.none())
    assert is_subsequence(answer, a) and is_subsequence(answer, b)
    assert len(answer) == reference_lcs_length(a, b)


# -- The rest of the module: each topic against brute force or plain recursion ----------

import itertools  # noqa: E402

from topics.dynamic_programming import (  # noqa: E402
    coin_change,
    edit_distance,
    fibonacci,
    kadane,
    knapsack_01,
    matrix_chain_multiplication,
    rod_cutting,
    subset_sum,
)
from topics.dynamic_programming import longest_increasing_subsequence as lis  # noqa: E402


def subsets(n: int):
    """Every set of indices below n, each in increasing order."""
    return itertools.chain.from_iterable(itertools.combinations(range(n), size) for size in range(n + 1))


@given(n=st.integers(0, 15))
def test_fibonacci(n):
    t = Tracer.none()
    a, b = 0, 1
    for _ in range(n):
        a, b = b, a + b
    calls = t.array("calls", [0] * (n + 1))
    assert fibonacci.fib_naive(n, calls, t) == a
    assert sum(calls.to_list()) == 2 * b - 1  # the size of the recursion tree
    assert fibonacci.fib_memo(n, t.array("memo", [fibonacci.UNKNOWN] * (n + 1)), t) == a
    assert fibonacci.fib_table(n, t) == a


@given(coins=st.lists(st.integers(1, 9), min_size=1, max_size=4, unique=True), amount=st.integers(0, 12))
def test_coin_change(coins, amount):
    t = Tracer.none()
    answer = coin_change.coin_change(t.array("coins", coins), amount, t)
    # Brute force: every multiset of coins, the smallest ones first.
    fewest = None
    for count in range(amount + 1):
        if any(sum(pick) == amount for pick in itertools.combinations_with_replacement(coins, count)):
            fewest = count
            break
    if fewest is None:
        assert answer is None
    else:
        assert answer is not None and all(coin in coins for coin in answer)
        assert sum(answer) == amount and len(answer) == fewest


@given(
    items=st.lists(st.tuples(st.integers(1, 8), st.integers(1, 20)), max_size=8),
    capacity=st.integers(0, 15),
)
def test_knapsack(items, capacity):
    weights = [weight for weight, _ in items]
    values = [value for _, value in items]
    taken = knapsack_01.knapsack(weights, values, capacity, Tracer.none())
    assert taken == sorted(set(taken)) and all(0 <= k < len(items) for k in taken)
    assert sum(weights[k] for k in taken) <= capacity
    best = max(
        sum(values[k] for k in chosen)
        for chosen in subsets(len(items))
        if sum(weights[k] for k in chosen) <= capacity
    )
    assert sum(values[k] for k in taken) == best


def reference_edit_distance(a: str, b: str) -> int:
    """Top-down recursion on suffixes that always tries all three edits."""

    @lru_cache(maxsize=None)
    def cost(i: int, j: int) -> int:
        if i == len(a):
            return len(b) - j
        if j == len(b):
            return len(a) - i
        return min(cost(i + 1, j) + 1, cost(i, j + 1) + 1, cost(i + 1, j + 1) + (a[i] != b[j]))

    return cost(0, 0)


@given(a=st.text("ABCD", max_size=10), b=st.text("ABCD", max_size=10))
def test_edit_distance(a, b):
    top, bottom = edit_distance.edit_distance(a, b, Tracer.none())
    gap = edit_distance.GAP
    assert top.replace(gap, "") == a and bottom.replace(gap, "") == b
    assert len(top) == len(bottom) and (gap, gap) not in zip(top, bottom)
    assert sum(x != y for x, y in zip(top, bottom)) == reference_edit_distance(a, b)


@given(values=st.lists(st.integers(0, 12), max_size=10))
def test_longest_increasing_subsequence(values):
    t = Tracer.none()
    indices = lis.longest_increasing_subsequence(t.array("a", values), t)
    assert all(0 <= k < len(values) for k in indices)
    assert all(i < j and values[i] < values[j] for i, j in zip(indices, indices[1:]))
    longest = max(
        len(chosen)
        for chosen in subsets(len(values))
        if all(values[i] < values[j] for i, j in zip(chosen, chosen[1:]))
    )
    assert len(indices) == longest


@given(values=st.lists(st.integers(-20, 20), min_size=1, max_size=30))
def test_kadane(values):
    t = Tracer.none()
    lo, hi, total = kadane.max_subarray(t.array("a", values), t)
    assert 0 <= lo <= hi < len(values) and sum(values[lo : hi + 1]) == total
    assert total == max(sum(values[i : j + 1]) for i in range(len(values)) for j in range(i, len(values)))


@given(prices=st.lists(st.integers(1, 30), max_size=10))
def test_rod_cutting(prices):
    t = Tracer.none()
    n = len(prices)
    pieces = rod_cutting.rod_cutting(t.array("price", [0] + prices), t)
    assert all(1 <= piece <= n for piece in pieces) and sum(pieces) == n
    # Brute force: every choice of which of the n - 1 marks to cut at.
    best = 0
    for cuts in subsets(n - 1):
        ends = [0] + [mark + 1 for mark in cuts] + [n]
        best = max(best, sum(prices[hi - lo - 1] for lo, hi in zip(ends, ends[1:])))
    assert sum(prices[piece - 1] for piece in pieces) == best


@given(values=st.lists(st.integers(1, 12), max_size=8), target=st.integers(0, 20))
def test_subset_sum(values, target):
    chosen = subset_sum.subset_sum(values, target, Tracer.none())
    possible = any(sum(values[k] for k in picked) == target for picked in subsets(len(values)))
    if not possible:
        assert chosen is None
    else:
        assert chosen is not None and chosen == sorted(set(chosen))
        assert all(0 <= k < len(values) for k in chosen)
        assert sum(values[k] for k in chosen) == target


def cheapest_chain(dims: list[int], i: int, j: int) -> int:
    """Plain recursion over every place to make the last multiplication of matrices i..j."""
    if i == j:
        return 0
    return min(
        cheapest_chain(dims, i, k) + cheapest_chain(dims, k + 1, j) + dims[i] * dims[k + 1] * dims[j + 1]
        for k in range(i, j)
    )


def multiply_out(order: str, dims: list[int]) -> tuple[int, list[int]]:
    """Carry out a bracketed order such as "((A B) C)": return its cost and the matrices it uses."""
    tokens = order.replace("(", " ( ").replace(")", " ) ").split()
    position = 0

    def product() -> tuple[int, int, int, list[int]]:
        nonlocal position
        token = tokens[position]
        position += 1
        if token != "(":
            k = ord(token) - ord("A")
            return dims[k], dims[k + 1], 0, [k]
        rows, inner, left_cost, left_used = product()
        inner_again, cols, right_cost, right_used = product()
        assert inner == inner_again and tokens[position] == ")"
        position += 1
        return rows, cols, left_cost + right_cost + rows * inner * cols, left_used + right_used

    _, _, cost, used = product()
    assert position == len(tokens)
    return cost, used


@given(dims=st.lists(st.integers(1, 9), min_size=2, max_size=8))
def test_matrix_chain_multiplication(dims):
    n = len(dims) - 1
    cost, order = matrix_chain_multiplication.matrix_chain(dims, Tracer.none())
    order_cost, used = multiply_out(order, dims)
    assert used == list(range(n))
    assert cost == order_cost == cheapest_chain(dims, 0, n - 1)


# -- greedy: activity selection and the fractional knapsack ----------------------------

from fractions import Fraction  # noqa: E402

from topics.dynamic_programming import activity_selection, fractional_knapsack  # noqa: E402


def compatible(starts: list[int], finishes: list[int], chosen) -> bool:
    """No two of the chosen activities overlap: in order of finish, each starts when the one before is over."""
    in_order = sorted(chosen, key=lambda k: (finishes[k], starts[k]))
    return all(finishes[a] <= starts[b] for a, b in zip(in_order, in_order[1:]))


def most_compatible(starts: list[int], finishes: list[int]) -> int:
    """Brute force: the size of the largest subset of activities that do not overlap."""
    n = len(starts)
    return max(
        len(subset)
        for size in range(n + 1)
        for subset in itertools.combinations(range(n), size)
        if compatible(starts, finishes, subset)
    )


timed_activities = st.lists(st.tuples(st.integers(0, 12), st.integers(1, 6)), max_size=9).map(
    lambda pairs: ([start for start, _ in pairs], [start + length for start, length in pairs])
)


@given(activities=timed_activities)
def test_activity_selection_against_every_subset(activities):
    starts, finishes = activities
    chosen = activity_selection.select_activities(starts, finishes, Tracer.none())
    assert len(set(chosen)) == len(chosen)
    assert compatible(starts, finishes, chosen)
    assert len(chosen) == most_compatible(starts, finishes)


def greedy_by(starts: list[int], finishes: list[int], key) -> int:
    """How many activities a greedy rule fits in, taking them in the order `key` gives."""
    chosen: list[int] = []
    for k in sorted(range(len(starts)), key=key):
        if compatible(starts, finishes, chosen + [k]):
            chosen.append(k)
    return len(chosen)


def test_the_other_greedy_rules_do_worse_where_the_lesson_says_so():
    starts, finishes = [1, 4, 6, 9, 11], [5, 7, 10, 12, 15]  # the input "Where shortest first does worse"
    assert len(activity_selection.select_activities(starts, finishes, Tracer.none())) == 3
    assert greedy_by(starts, finishes, lambda k: (finishes[k] - starts[k], k)) == 2
    starts, finishes = [0, 1, 5, 9, 13], [20, 4, 8, 12, 16]  # the input "Where earliest start does worse"
    assert len(activity_selection.select_activities(starts, finishes, Tracer.none())) == 4
    assert greedy_by(starts, finishes, lambda k: (starts[k], k)) == 1


def best_value_by_unit_pieces(weights: list[int], values: list[int], capacity: int) -> Fraction:
    """Cut every item into pieces of weight 1 and keep the `capacity` most valuable pieces. Exact arithmetic."""
    pieces = [Fraction(value, weight) for weight, value in zip(weights, values) for _ in range(weight)]
    return sum(sorted(pieces, reverse=True)[:capacity], Fraction(0))


@given(
    items=st.lists(st.tuples(st.integers(1, 12), st.integers(0, 40)), max_size=8),
    capacity=st.integers(0, 60),
)
def test_fractional_knapsack_against_unit_pieces(items, capacity):
    weights = [weight for weight, _ in items]
    values = [value for _, value in items]
    taken, total = fractional_knapsack.fractional_knapsack(weights, values, capacity, Tracer.none())
    assert all(0 <= taken[k] <= weights[k] for k in range(len(items)))
    assert sum(taken) == min(capacity, sum(weights))  # the knapsack is full unless everything fits
    exact = sum((Fraction(values[k] * taken[k], weights[k]) for k in range(len(items))), Fraction(0))
    assert exact == best_value_by_unit_pieces(weights, values, capacity)
    assert abs(total - exact) < 1e-9
    assert sum(1 for k in range(len(items)) if 0 < taken[k] < weights[k]) <= 1  # at most one item is cut
