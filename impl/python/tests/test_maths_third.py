"""Pascal's triangle, Euler's totient, the segmented sieve, the Chinese remainder theorem, Pollard's rho, matrix
exponentiation, Diffie-Hellman and big integer arithmetic, each checked against an independent reference:
brute force, the standard library or Python's own integers."""

import math

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from fuzzing.maths_third import is_prime
from topics.mathematics import (
    big_integer_arithmetic,
    chinese_remainder_theorem,
    diffie_hellman,
    euler_totient,
    matrix_exponentiation,
    pascals_triangle,
    pollard_rho,
    segmented_sieve,
)

# -- Pascal's triangle -----------------------------------------------------------------


@given(rows=st.integers(1, 32))
def test_pascal_entries_are_binomial_coefficients(rows):
    triangle = pascals_triangle.build(rows, Tracer.none())
    for n in range(rows):
        for k in range(rows):
            assert triangle.value(n, k) == (math.comb(n, k) if k <= n else 0)


@given(rows=st.integers(1, 20))
def test_pascal_patterns(rows):
    t = Tracer.none()
    triangle = pascals_triangle.build(rows, t)
    assert pascals_triangle.row_sums(triangle, t) == [2**n for n in range(rows)]
    fibonacci = [1, 1]
    while len(fibonacci) < rows:
        fibonacci.append(fibonacci[-1] + fibonacci[-2])
    assert pascals_triangle.shallow_diagonals(triangle, t) == fibonacci[:rows]
    odd = sum(1 for n in range(rows) for k in range(n + 1) if math.comb(n, k) % 2 == 1)
    assert pascals_triangle.odd_entries(triangle, t) == odd


@given(data=st.data())
def test_pascal_hockey_stick(data):
    rows = data.draw(st.integers(2, 20))
    column = data.draw(st.integers(0, rows - 2))
    last = data.draw(st.integers(column, rows - 2))
    t = Tracer.none()
    triangle = pascals_triangle.build(rows, t)
    assert pascals_triangle.hockey_stick(triangle, column, last, t) == sum(
        math.comb(n, column) for n in range(column, last + 1)
    )


# -- Euler's totient -------------------------------------------------------------------


def totient_by_counting(n: int) -> int:
    return sum(1 for k in range(1, n + 1) if math.gcd(k, n) == 1)


@given(n=st.integers(1, 3000))
def test_totient_by_factors_against_counting(n):
    assert euler_totient.totient(n, Tracer.none()) == totient_by_counting(n)


def test_totient_of_large_numbers():
    for n, phi in [(2147483647, 2147483646), (2147483646, 2 * 3 * 6 * 10 * 30 * 150 * 330), (2**30, 2**29),
                   (46337 * 46327, 46336 * 46326)]:
        assert euler_totient.totient(n, Tracer.none()) == phi


@given(n=st.integers(0, 300))
def test_totient_sieve_against_counting(n):
    t = Tracer.none()
    phi = t.grid("phi", euler_totient.sieve_table(n))
    euler_totient.totient_sieve(phi, n, t)
    found = [phi.value(phi.row(k), phi.col(k)) for k in range(1, n + 1)]
    assert found == [totient_by_counting(k) for k in range(1, n + 1)]


# -- segmented sieve -------------------------------------------------------------------


@given(n=st.integers(0, 2**31 - 1))
def test_integer_square_root(n):
    assert segmented_sieve.integer_square_root(n) == math.isqrt(n)


@given(high=st.integers(0, 5000), length=st.integers(0, 300), block=st.integers(1, 40))
def test_segmented_sieve_against_trial_division(high, length, block):
    low = max(0, high - length)
    found = segmented_sieve.segmented_sieve(low, high, block, Tracer.none())
    assert found == [k for k in range(low, high + 1) if is_prime(k)]


# -- Chinese remainder theorem ---------------------------------------------------------


@given(st.lists(st.integers(1, 30), min_size=1, max_size=4), st.data())
def test_chinese_remainder_against_search(moduli, data):
    pairs = [[data.draw(st.integers(0, m - 1)), m] for m in moduli]
    if data.draw(st.booleans()):  # make a solution likely
        x = data.draw(st.integers(0, 10**6))
        pairs = [[x % m, m] for m in moduli]
    lcm = math.lcm(*moduli)
    solutions = [x for x in range(lcm) if all(x % m == a for a, m in pairs)]
    found = chinese_remainder_theorem.chinese_remainder(pairs, Tracer.none())
    if solutions:
        assert found == (solutions[0], lcm)
        assert len(solutions) == 1
    else:
        assert found is None


def test_chinese_remainder_with_large_moduli():
    pairs = [[123, 1009], [456, 2003], [789, 1061]]
    x, modulus = chinese_remainder_theorem.chinese_remainder(pairs, Tracer.none())
    assert modulus == 1009 * 2003 * 1061
    assert all(x % m == a for a, m in pairs)


# -- Pollard's rho ---------------------------------------------------------------------


@given(st.integers(1, 40000), st.integers(1, 2000), st.integers(0, 9))
def test_pollard_rho_finds_a_proper_factor(a, b, start):
    n = (2 * a + 1) * (2 * b + 1)
    d = pollard_rho.pollard_rho(n, start % n, Tracer.none())
    assert 1 < d < n and n % d == 0


def test_pollard_rho_on_every_small_odd_composite():
    for n in range(9, 5000, 2):
        if not is_prime(n):
            d = pollard_rho.pollard_rho(n, 2, Tracer.none())
            assert 1 < d < n and n % d == 0


def test_pollard_rho_examples():
    assert pollard_rho.pollard_rho(8051, 2, Tracer.none()) == 97
    assert pollard_rho.pollard_rho(3149, 2, Tracer.none()) == 47  # only with c = 2
    assert pollard_rho.attempt(3149, 1, 2, Tracer.none()) == 3149
    assert pollard_rho.pollard_rho(2003 * 999983, 2, Tracer.none()) == 2003


# -- matrix exponentiation -------------------------------------------------------------


def fibonacci_by_steps(n: int, modulus: int) -> int:
    a, b = 0, 1
    for _ in range(n):
        a, b = b, a + b
        if modulus > 0:
            a, b = a % modulus, b % modulus
    return a % modulus if modulus > 0 else a


@given(n=st.integers(0, 45))
def test_fibonacci_without_modulus(n):
    assert matrix_exponentiation.fibonacci(n, 0, Tracer.none()) == fibonacci_by_steps(n, 0)


@given(n=st.integers(0, 3000), modulus=st.integers(1, 2**31 - 1))
def test_fibonacci_with_modulus(n, modulus):
    assert matrix_exponentiation.fibonacci(n, modulus, Tracer.none()) == fibonacci_by_steps(n, modulus)


# -- Diffie-Hellman --------------------------------------------------------------------


@st.composite
def exchanges(draw):
    p = draw(st.sampled_from([5, 7, 11, 23, 47, 59, 101, 65537, 1000000007, 2147483647]))
    return p, draw(st.integers(2, p - 1)), draw(st.integers(1, p - 2)), draw(st.integers(1, p - 2))


@given(exchanges())
def test_both_sides_reach_the_same_secret(exchange):
    p, g, a, b = exchange
    _, secret = diffie_hellman.exchange(p, g, a, b, Tracer.none())
    assert secret == pow(g, a * b, p)


@given(exchanges().filter(lambda e: e[0] < 200))
def test_the_eavesdropper_finds_the_secret_for_a_small_prime(exchange):
    p, g, a, b = exchange
    t = Tracer.none()
    public, secret = diffie_hellman.exchange(p, g, a, b, t)
    assert diffie_hellman.eavesdrop(public, t) == secret


# -- big integer arithmetic ------------------------------------------------------------

numbers = st.integers(0, 10**30).map(str)


@given(x=numbers, y=numbers)
def test_big_addition_against_python(x, y):
    assert big_integer_arithmetic.add(x, y, Tracer.none()) == str(int(x) + int(y))


@given(x=numbers, y=numbers)
def test_big_multiplication_against_python(x, y):
    assert big_integer_arithmetic.multiply(x, y, Tracer.none()) == str(int(x) * int(y))
