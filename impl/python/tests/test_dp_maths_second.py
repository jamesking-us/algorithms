"""Huffman coding, Karatsuba, Viterbi, optimal search trees, Miller-Rabin and Gaussian elimination,
each checked against an independent reference: brute force or the standard library."""

import heapq
import itertools
import math
from fractions import Fraction

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from fuzzing.dp_maths_second import SPECIAL
from topics.dynamic_programming import huffman_coding, optimal_binary_search_tree, viterbi
from topics.mathematics import gaussian_elimination, miller_rabin
from topics.recursion import karatsuba_multiplication

# -- Huffman coding --------------------------------------------------------------------


def cheapest_code_length(frequencies: list[int]) -> int:
    """The weighted length of an optimal prefix code: every merge adds the weight of the merged tree."""
    heap = list(frequencies)
    heapq.heapify(heap)
    total = 0
    while len(heap) > 1:
        merged = heapq.heappop(heap) + heapq.heappop(heap)
        total += merged
        heapq.heappush(heap, merged)
    return total


def decode(bits: str, codes: dict[str, str]) -> str:
    symbol_of = {code: symbol for symbol, code in codes.items()}
    message, word = "", ""
    for bit in bits:
        word += bit
        if word in symbol_of:
            message += symbol_of[word]
            word = ""
    assert word == ""
    return message


@st.composite
def alphabets(draw):
    count = draw(st.integers(1, 10))
    symbols = "abcdefghij"[:count]
    frequencies = draw(st.lists(st.integers(1, 60), min_size=count, max_size=count))
    message = draw(st.text(alphabet=symbols, max_size=20))
    return symbols, frequencies, message


@given(alphabets())
def test_huffman_code_is_optimal_and_decodable(alphabet):
    symbols, frequencies, message = alphabet
    codes, encoded = huffman_coding.huffman(symbols, frequencies, message, Tracer.none())
    assert sorted(codes) == sorted(symbols)
    words = list(codes.values())
    assert all(set(word) <= {"0", "1"} and word for word in words)
    assert not any(a != b and b.startswith(a) for a in words for b in words)  # no code begins another
    assert decode(encoded, codes) == message
    weighted = sum(frequencies[k] * len(codes[symbols[k]]) for k in range(len(symbols)))
    if len(symbols) > 1:
        assert weighted == cheapest_code_length(frequencies)
        assert sum(Fraction(1, 2 ** len(word)) for word in words) == 1  # a full tree: no bit pattern is wasted
    else:
        assert codes == {symbols: "0"}


def test_huffman_breaks_ties_by_age():
    """Equal weights leave the queue oldest first, so four equal symbols pair up in order."""
    codes, _ = huffman_coding.huffman("abcd", [1, 1, 1, 1], "", Tracer.none())
    assert codes == {"a": "00", "b": "01", "c": "10", "d": "11"}


# -- Karatsuba multiplication ----------------------------------------------------------


@given(x=st.integers(0, 10**8 - 1), y=st.integers(0, 10**8 - 1))
def test_karatsuba_against_builtin_multiplication(x, y):
    karatsuba = karatsuba_multiplication.Karatsuba(Tracer.none())
    assert karatsuba.multiply(x, y) == x * y
    size = max(len(str(x)), len(str(y)))
    levels = math.ceil(math.log2(size))  # each level halves the length and triples the calls
    assert karatsuba.multiplications <= 3**levels
    if x == 0 or y == 0:
        assert karatsuba.multiplications == 0


def test_karatsuba_counts():
    for x, y, expected in [(6174, 2538, 9), (7, 8, 1), (12, 34, 3), (11, 11, 2)]:
        karatsuba = karatsuba_multiplication.Karatsuba(Tracer.none())
        assert karatsuba.multiply(x, y) == x * y
        assert karatsuba.multiplications == expected


# -- Viterbi ---------------------------------------------------------------------------


def sequence_cost(start, transition, emission, observations, path) -> int:
    total = start[path[0]] + emission[path[0]][observations[0]]
    for k in range(1, len(observations)):
        total += transition[path[k - 1]][path[k]] + emission[path[k]][observations[k]]
    return total


@st.composite
def models(draw):
    n = draw(st.integers(1, 4))
    m = draw(st.integers(1, 3))
    costs = st.integers(0, 40)
    start = draw(st.lists(costs, min_size=n, max_size=n))
    transition = draw(st.lists(st.lists(costs, min_size=n, max_size=n), min_size=n, max_size=n))
    emission = draw(st.lists(st.lists(costs, min_size=m, max_size=m), min_size=n, max_size=n))
    observations = draw(st.lists(st.integers(0, m - 1), min_size=1, max_size=6))
    return n, m, start, transition, emission, observations


@given(models())
def test_viterbi_against_every_sequence(model):
    n, m, start, transition, emission, observations = model
    states = [f"s{k}" for k in range(n)]
    symbols = [f"o{k}" for k in range(m)]
    total, path = viterbi.viterbi(states, symbols, start, transition, emission, observations, Tracer.none())
    assert len(path) == len(observations) and all(0 <= s < n for s in path)
    assert sequence_cost(start, transition, emission, observations, path) == total
    assert total == min(
        sequence_cost(start, transition, emission, observations, candidate)
        for candidate in itertools.product(range(n), repeat=len(observations))
    )


# -- optimal binary search tree --------------------------------------------------------


def cheapest_tree(frequencies: tuple[int, ...], depth: int = 1) -> int:
    """Brute force: try every root, with the keys to its left and right one level further down."""
    if not frequencies:
        return 0
    return min(
        frequencies[r] * depth + cheapest_tree(frequencies[:r], depth + 1) + cheapest_tree(frequencies[r + 1 :], depth + 1)
        for r in range(len(frequencies))
    )


def tree_cost(root: list[list[int]], frequencies: list[int], i: int, j: int, depth: int = 1) -> int:
    """The comparisons made by the tree that the root table describes for keys i..j."""
    if i > j:
        return 0
    r = root[i][j]
    assert i <= r <= j
    return (frequencies[r] * depth + tree_cost(root, frequencies, i, r - 1, depth + 1)
            + tree_cost(root, frequencies, r + 1, j, depth + 1))


@given(frequencies=st.lists(st.integers(0, 30), min_size=1, max_size=7))
def test_optimal_search_tree_against_every_tree(frequencies):
    keys = [10 * (k + 1) for k in range(len(frequencies))]
    best = optimal_binary_search_tree.OptimalSearchTree(keys, frequencies, Tracer.none())
    cost = best.fill()
    best.grow(0, len(keys) - 1)
    assert cost == cheapest_tree(tuple(frequencies))
    assert cost == tree_cost(best.root, frequencies, 0, len(keys) - 1)


# -- Miller-Rabin ----------------------------------------------------------------------


def is_prime_by_trial_division(n: int) -> bool:
    return n >= 2 and all(n % d != 0 for d in range(2, math.isqrt(n) + 1))


def test_miller_rabin_on_every_small_number():
    for n in range(0, 20_000):
        assert miller_rabin.is_prime(n, Tracer.none()) == is_prime_by_trial_division(n), n


def test_miller_rabin_on_numbers_built_to_fool_it():
    for n in SPECIAL + [3215031751 % 2**31, 2**31 - 2, 46337 * 46337, 46349 * 46351]:
        assert miller_rabin.is_prime(n, Tracer.none()) == is_prime_by_trial_division(n), n


@given(n=st.integers(0, 2**31 - 1))
def test_miller_rabin_against_trial_division(n):
    assert miller_rabin.is_prime(n, Tracer.none()) == is_prime_by_trial_division(n)


@given(base=st.integers(0, 2**31 - 1), exponent=st.integers(0, 2**31 - 1), modulus=st.integers(2, 2**31 - 1))
def test_power_mod(base, exponent, modulus):
    assert miller_rabin.power_mod(base, exponent, modulus) == pow(base, exponent, modulus)


# -- Gaussian elimination --------------------------------------------------------------


def determinant(a: list[list[int]]) -> int:
    """By the definition: a sum over all permutations."""
    n = len(a)
    total = 0
    for columns in itertools.permutations(range(n)):
        inversions = sum(columns[i] > columns[j] for i in range(n) for j in range(i + 1, n))
        total += (-1) ** inversions * math.prod(a[i][columns[i]] for i in range(n))
    return total


def cramer(values: list[list[int]]) -> list[Fraction] | None:
    """Cramer's rule: each unknown is a ratio of two determinants."""
    n = len(values)
    a = [row[:n] for row in values]
    det = determinant(a)
    if det == 0:
        return None
    solution = []
    for k in range(n):
        replaced = [row[:k] + [values[i][n]] + row[k + 1 :] for i, row in enumerate(a)]
        solution.append(Fraction(determinant(replaced), det))
    return solution


@st.composite
def systems(draw):
    n = draw(st.integers(1, 4))
    row = st.lists(st.integers(-6, 6), min_size=n + 1, max_size=n + 1)
    values = draw(st.lists(row, min_size=n, max_size=n))
    if n > 1 and draw(st.booleans()):  # make one equation the sum of two others, so that singular systems are common
        a, b, target = draw(st.permutations(range(n)))[:3] if n >= 3 else (0, 0, 1)
        values[target] = [values[a][j] + values[b][j] for j in range(n + 1)]
    return values


@given(systems())
def test_gaussian_elimination_against_cramers_rule(values):
    n = len(values)
    names = [f"x{k}" for k in range(n)]
    t = Tracer.none()
    m = t.grid("matrix", {"values": [list(row) for row in values], "col_labels": names + ["="]})
    solution = gaussian_elimination.solve(m, names, t)
    expected = cramer(values)
    if expected is None:
        assert solution is None
        return
    assert solution is not None
    assert [Fraction(text) for text in solution] == expected
    for text, value in zip(solution, expected):  # lowest terms, sign on the numerator
        assert text == (str(value.numerator) if value.denominator == 1 else f"{value.numerator}/{value.denominator}")
    for row in values:
        assert sum(row[k] * expected[k] for k in range(n)) == row[n]


def test_fraction_text():
    assert gaussian_elimination.fraction_text(6, 4) == "3/2"
    assert gaussian_elimination.fraction_text(-6, 4) == "-3/2"
    assert gaussian_elimination.fraction_text(6, -4) == "-3/2"
    assert gaussian_elimination.fraction_text(-6, -3) == "2"
    assert gaussian_elimination.fraction_text(0, -5) == "0"
