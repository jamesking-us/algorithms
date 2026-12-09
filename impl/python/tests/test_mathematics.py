"""Mathematical topics checked against independent reference computations."""

from collections import Counter
from itertools import permutations

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.mathematics import number_table
from topics.mathematics import fisher_yates_shuffle as fisher_yates
from topics.mathematics import sieve_of_eratosthenes as sieve


def is_prime_by_trial_division(m: int) -> bool:
    return m >= 2 and all(m % d != 0 for d in range(2, m))


@given(n=st.integers(1, 400), cols=st.integers(1, 12))
def test_sieve_against_trial_division(n, cols):
    t = Tracer.none()
    primes = sieve.sieve_of_eratosthenes(t.grid("numbers", number_table(n, cols)), t, n)
    assert primes == [m for m in range(1, n + 1) if is_prime_by_trial_division(m)]


def reference_shuffle(values: list[int], seed: int) -> list[int]:
    """Deal into a second list instead of swapping: draw a random value from the hand for each place,
    last place first, and close the gap it leaves with the hand's last value."""
    prng = Prng(seed)
    hand = list(values)
    dealt = list(values)
    for place in range(len(values) - 1, 0, -1):
        drawn = prng.next_int(len(hand))
        dealt[place] = hand[drawn]
        hand[drawn] = hand[-1]
        hand.pop()
    if hand:
        dealt[0] = hand[0]
    return dealt


@given(values=st.lists(st.integers(-1000, 1000), max_size=40), seed=st.integers(0, 2**63 - 1))
def test_shuffle_is_the_specified_permutation(values, seed):
    t = Tracer.none()
    a = t.array("a", values)
    fisher_yates.fisher_yates_shuffle(a, Prng(seed))
    assert sorted(a.to_list()) == sorted(values)  # nothing lost, nothing duplicated
    assert a.to_list() == reference_shuffle(values, seed)
    library = list(values)
    Prng(seed).shuffle(library)
    assert a.to_list() == library


def test_shuffle_makes_every_ordering_about_equally_often():
    """Over many seeds each of the 24 orderings of four values should turn up about 1/24 of the time."""
    runs = 24_000
    seen: Counter = Counter()
    for seed in range(runs):
        t = Tracer.none()
        a = t.array("a", [1, 2, 3, 4])
        fisher_yates.fisher_yates_shuffle(a, Prng(seed))
        seen[tuple(a.to_list())] += 1
    assert set(seen) == set(permutations([1, 2, 3, 4]))
    expected = runs / 24
    assert all(abs(count - expected) < 0.15 * expected for count in seen.values())


# -- Euclid's algorithm ----------------------------------------------------------------

import math  # noqa: E402
from fractions import Fraction  # noqa: E402

from topics.mathematics import euclid_gcd, extended_euclid, fast_exponentiation  # noqa: E402
from topics.mathematics import linear_congruential_generator as lcg  # noqa: E402
from topics.mathematics import monte_carlo_estimation as monte_carlo  # noqa: E402
from topics.mathematics import newtons_method, reservoir_sampling  # noqa: E402


@given(a=st.integers(0, 2**31 - 1), b=st.integers(0, 2**31 - 1))
def test_gcd_like_the_library(a, b):
    assert euclid_gcd.gcd(a, b, Tracer.none()) == math.gcd(a, b)


def test_consecutive_fibonacci_numbers_are_the_smallest_worst_case():
    """Lamé: n divisions need a divisor of at least the n-th Fibonacci number after the first, and that one does it."""
    fibonacci = [1, 2]
    while fibonacci[-1] < 200:
        fibonacci.append(fibonacci[-1] + fibonacci[-2])
    for n in range(1, len(fibonacci)):
        smaller, larger = fibonacci[n - 1], fibonacci[n]
        assert euclid_gcd.count_divisions(larger, smaller) == n
        assert all(euclid_gcd.count_divisions(a, b) < n for b in range(1, smaller) for a in range(b, 2 * larger))


# -- fast exponentiation ---------------------------------------------------------------


@given(n=st.integers(0, 2**31 - 1))
def test_binary_digits_like_the_library(n):
    assert fast_exponentiation.binary_digits(n) == [int(digit) for digit in bin(n)[2:]]


@given(base=st.integers(0, 2**31 - 1), exponent=st.integers(0, 2**31 - 1), modulus=st.integers(1, 2**31 - 1))
def test_power_mod_like_the_library(base, exponent, modulus):
    assert fast_exponentiation.power_mod(base, exponent, modulus, Tracer.none()) == pow(base, exponent, modulus)


# -- extended Euclid -------------------------------------------------------------------


@given(a=st.integers(0, 2**30 - 1), b=st.integers(0, 2**30 - 1))
def test_extended_gcd_gives_the_gcd_and_coefficients_that_make_it(a, b):
    g, x, y = extended_euclid.extended_gcd(a, b, Tracer.none())
    assert g == math.gcd(a, b)
    assert a * x + b * y == g
    assert abs(x) <= max(b, 1) and abs(y) <= max(a, 1)  # the coefficients never outgrow the inputs


@given(a=st.integers(0, 2**30 - 1), modulus=st.integers(2, 2**30 - 1))
def test_modular_inverse_like_the_library(a, modulus):
    try:
        expected = pow(a, -1, modulus)
    except ValueError:
        expected = None
    assert extended_euclid.modular_inverse(a, modulus, Tracer.none()) == expected


# -- Newton's method -------------------------------------------------------------------


def run_newton(coefficients, start, tolerance=1e-12, max_steps=60):
    t = Tracer.none()
    plane = t.plane("curve", {"x_min": -1, "x_max": 1, "y_min": -1, "y_max": 1})
    chart = t.plot("estimates", ["estimate"])
    return newtons_method.newton(coefficients, start, tolerance, max_steps, plane, chart, t)


@given(
    coefficients=st.lists(st.integers(-9, 9), min_size=1, max_size=6),
    x=st.fractions(-4, 4, max_denominator=16),
)
def test_value_and_slope_against_exact_arithmetic(coefficients, x):
    exact_value = sum(c * x**k for k, c in enumerate(coefficients))
    exact_slope = sum(k * c * x ** (k - 1) for k, c in enumerate(coefficients) if k > 0)
    floats = [float(c) for c in coefficients]
    assert math.isclose(newtons_method.value(floats, float(x)), exact_value, rel_tol=1e-9, abs_tol=1e-9)
    assert math.isclose(newtons_method.slope(floats, float(x)), exact_slope, rel_tol=1e-9, abs_tol=1e-9)


@given(n=st.integers(1, 10_000), start=st.floats(0.01, 1000))
def test_newton_finds_square_roots(n, start):
    root = run_newton([-float(n), 0.0, 1.0], start, tolerance=1e-9 * n)
    assert root is not None
    assert math.isclose(root, math.sqrt(n), rel_tol=1e-8)


def test_newton_reports_a_loop_and_a_flat_tangent():
    cubic = [2.0, -2.0, 0.0, 1.0]
    assert run_newton(cubic, 0.0, max_steps=50) is None  # 0, 1, 0, 1, ... for ever
    assert run_newton([-2.0, 0.0, 1.0], 0.0) is None  # the tangent at 0 is level
    root = run_newton(cubic, 0.5)
    assert root is not None and abs(newtons_method.value(cubic, root)) <= 1e-12


# -- Monte Carlo estimation ------------------------------------------------------------


def run_monte_carlo(count, seed):
    t = Tracer.none()
    plane = t.plane("square", {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1})
    chart = t.plot("running estimate", ["estimate", "pi"])
    return monte_carlo.estimate_pi(plane, chart, t, count, Prng(seed))


@given(count=st.integers(1, 300), seed=st.integers(0, 2**63 - 1))
def test_estimate_is_four_times_the_share_of_points_inside(count, seed):
    prng = Prng(seed)
    points = [(Fraction(prng.next_double()), Fraction(prng.next_double())) for _ in range(count)]
    inside = sum(1 for x, y in points if x * x + y * y <= 1)  # exact arithmetic, no rounding
    assert run_monte_carlo(count, seed) == 4 * inside / count


def test_estimate_closes_in_on_pi():
    """The error shrinks like 1.64 / sqrt(n). With 40,000 points, four standard errors is 0.033."""
    for seed in range(5):
        assert abs(run_monte_carlo(40_000, seed) - math.pi) < 0.033


def test_quarter_circle_is_on_the_unit_circle():
    arc = monte_carlo.quarter_circle(32)
    assert len(arc) == 33
    for k, (x, y) in enumerate(arc):
        angle = math.pi / 2 * k / 32
        assert math.isclose(x, math.cos(angle), abs_tol=1e-12) and math.isclose(y, math.sin(angle), abs_tol=1e-12)


# -- reservoir sampling ----------------------------------------------------------------


def reference_sample(stream: list[int], k: int, seed: int) -> list[int]:
    """Decide the fate of each position first, then read the survivors off: the last arrival to claim a slot keeps it."""
    prng = Prng(seed)
    claims = [i if i < k else prng.next_int(i + 1) for i in range(len(stream))]
    sample = []
    for slot in range(min(k, len(stream))):
        winner = max(i for i, claim in enumerate(claims) if claim == slot)
        sample.append(stream[winner])
    return sample


@given(stream=st.lists(st.integers(-1000, 1000), max_size=40), k=st.integers(1, 8), seed=st.integers(0, 2**63 - 1))
def test_reservoir_sample_is_the_specified_sample(stream, k, seed):
    t = Tracer.none()
    sample = reservoir_sampling.reservoir_sample(t.array("stream", stream), k, Prng(seed), t)
    assert sample == reference_sample(stream, k, seed)
    assert len(sample) == min(k, len(stream))
    remaining = Counter(stream)
    remaining.subtract(sample)
    assert all(count >= 0 for count in remaining.values())  # every sampled item came from the stream
    if len(stream) <= k:
        assert sample == stream


def test_reservoir_keeps_every_item_about_equally_often():
    """Over many seeds each of 10 items should be in a sample of 3 about 3/10 of the time."""
    runs = 20_000
    seen: Counter = Counter()
    for seed in range(runs):
        t = Tracer.none()
        seen.update(reservoir_sampling.reservoir_sample(t.array("stream", list(range(10))), 3, Prng(seed), t))
    expected = runs * 3 / 10
    assert set(seen) == set(range(10))
    assert all(abs(count - expected) < 0.05 * expected for count in seen.values())


# -- linear congruential generator -----------------------------------------------------


def reference_cycle(multiplier: int, increment: int, modulus: int, seed: int, count: int):
    """Write the sequence out, then look for the earliest position whose value appeared before."""
    sequence = [seed]
    for _ in range(count):
        sequence.append((multiplier * sequence[-1] + increment) % modulus)
    for i in range(1, len(sequence)):
        if sequence[i] in sequence[:i]:
            lead = sequence.index(sequence[i])
            return lead, i - lead
    return None


@given(
    multiplier=st.integers(0, 2**31 - 1), increment=st.integers(0, 2**31 - 1),
    modulus=st.integers(1, 80), seed=st.integers(0, 79), count=st.integers(0, 100),
)
def test_generator_finds_the_first_repeat(multiplier, increment, modulus, seed, count):
    seed %= modulus
    found = lcg.generate(multiplier, increment, modulus, seed, count, Tracer.none())
    assert found == reference_cycle(multiplier, increment, modulus, seed, count)
    if found is not None:
        lead, period = found
        assert lead + period <= modulus  # the lead-in and the cycle are all different numbers


@given(
    bits=st.integers(2, 7), multiplier=st.integers(0, 127), increment=st.integers(0, 127), seed=st.integers(0, 127),
)
def test_full_period_exactly_when_hull_and_dobell_say_so(bits, multiplier, increment, seed):
    """For a power-of-two modulus: every number appears iff the increment is odd and the multiplier is 1 more than a multiple of 4."""
    modulus = 2**bits
    multiplier, increment, seed = multiplier % modulus, increment % modulus, seed % modulus
    found = lcg.generate(multiplier, increment, modulus, seed, modulus, Tracer.none())
    assert found is not None
    full = increment % 2 == 1 and multiplier % 4 == 1
    assert (found == (0, modulus)) == full
