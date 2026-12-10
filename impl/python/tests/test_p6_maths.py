"""The linear sieve, baby-step giant-step, continued fractions, Jacobi and Gauss-Seidel iteration, QR decomposition
and CORDIC, each checked against an independent reference: brute force, exact rational arithmetic, high-precision
decimals or the standard library."""

import io
import json
import math
from decimal import Decimal, getcontext
from fractions import Fraction

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p6_maths import (
    angle_and_steps,
    discrete_log_problem,
    is_prime,
    linear_system,
    matrix_to_factor,
    number_to_expand,
    sieve_limit,
)
from topics.mathematics import (
    baby_step_giant_step,
    continued_fractions,
    cordic,
    gauss_seidel,
    linear_sieve,
    qr_decomposition,
)

# -- Linear sieve ----------------------------------------------------------------------


def smallest_factor(n: int) -> int:
    d = 2
    while d * d <= n:
        if n % d == 0:
            return d
        d += 1
    return n


@given(n=st.integers(2, 400), columns=st.integers(3, 12))
def test_linear_sieve_primes_and_smallest_factors(n, columns):
    t = Tracer.none()
    numbers = t.grid("numbers", {"values": linear_sieve.layout(n, columns)})
    rows = (n + columns - 1) // columns
    factors = t.table("factors", [str(r) for r in range(rows)], [str(c) for c in range(columns)])
    primes = t.array("primes", [0] * linear_sieve.prime_count(n))
    assert linear_sieve.linear_sieve(numbers, factors, primes, t, n) == [k for k in range(2, n + 1) if is_prime(k)]
    for k in range(2, n + 1):
        assert factors.value((k - 1) // columns, (k - 1) % columns) == smallest_factor(k)


@given(n=st.integers(2, 120), columns=st.integers(3, 12))
def test_linear_sieve_crosses_each_composite_once(n, columns):
    """In the trace, every composite gets its smallest factor written exactly once; Eratosthenes crosses out
    the multiples of every prime, some numbers more than once."""
    out = io.StringIO()
    linear_sieve.run({"n": n, "columns": columns, "compare": True}, Tracer(out))
    events = [json.loads(line) for line in out.getvalue().splitlines()]
    writes = {}
    for e in events:
        if e["op"] == "grid.set" and e["id"] == "smallest factor":
            cell = e["r"] * columns + e["c"] + 1
            writes[cell] = writes.get(cell, 0) + 1
    assert writes == {k: 1 for k in range(2, n + 1)}
    crossings = sum(1 for e in events if e["op"] == "grid.set" and e["id"] == "Eratosthenes crossings")
    assert crossings == sum(len(range(p * p, n + 1, p)) for p in range(2, n + 1) if is_prime(p))


def test_linear_sieve_layout():
    assert linear_sieve.layout(12, 5) == [[None, 2, 3, 4, 5], [6, 7, 8, 9, 10], [11, 12, None, None, None]]


# -- Baby-step giant-step --------------------------------------------------------------


def brute_force_log(a: int, b: int, p: int) -> int | None:
    value = 1 % p
    for x in range(p):
        if value == b % p:
            return x
        value = value * a % p
    return None


@settings(max_examples=300)
@given(p=st.integers(2, 500).filter(is_prime), data=st.data())
def test_baby_step_giant_step_against_brute_force(p, data):
    a = data.draw(st.integers(1, p - 1))
    b = data.draw(st.integers(1, p - 1))
    buckets = data.draw(st.integers(1, 11))
    t = Tracer.none()
    m = baby_step_giant_step.steps_for(p)
    assert (m - 1) * (m - 1) < p <= m * m
    table = t.buckets("baby steps", buckets)
    steps = t.table("steps", ["baby", "giant"], [str(k) for k in range(m)])
    assert baby_step_giant_step.discrete_log(a, b, p, table, steps, t) == brute_force_log(a, b, p)


def test_baby_step_giant_step_power_mod():
    for base, exponent, modulus in [(2, 100, 101), (7, 0, 13), (5, 3, 1), (2147483646, 2147483645, 2147483647)]:
        assert baby_step_giant_step.power_mod(base, exponent, modulus) == pow(base, exponent, modulus)


# -- Continued fractions ---------------------------------------------------------------


def fraction_terms(numerator: int, denominator: int) -> list[int]:
    terms = []
    x = Fraction(numerator, denominator)
    while True:
        a = math.floor(x)
        terms.append(a)
        if x == a:
            return terms
        x = 1 / (x - a)


def decimal_terms(p: int, d: int, q: int, count: int) -> list[int]:
    getcontext().prec = 120
    x = (Decimal(p) + Decimal(d).sqrt()) / Decimal(q)
    terms = []
    for _ in range(count):
        a = int(x)  # x stays positive
        terms.append(a)
        x = 1 / (x - a)
    return terms


def table_for(rows: int) -> tuple[Tracer, object, object]:
    t = Tracer.none()
    table = t.table("expansion", [str(k) for k in range(rows)], ["top", "bottom", "a", "p", "q", "p/q", "error"])
    return t, table, t.plot("convergents", ["p/q", "x"])


@given(numerator=st.integers(1, 10**6), denominator=st.integers(1, 10**6))
def test_continued_fraction_of_a_fraction(numerator, denominator):
    rows = continued_fractions.count_terms(numerator, denominator)
    t, table, chart = table_for(rows)
    terms = continued_fractions.expand_fraction(numerator, denominator, table, chart, t)
    assert terms == fraction_terms(numerator, denominator)
    last = Fraction(numerator, denominator)
    assert (table.value(rows - 1, continued_fractions.P), table.value(rows - 1, continued_fractions.Q)) == (
        last.numerator, last.denominator)
    # The convergents alternate around x and each is closer than the one before.
    errors = [Fraction(table.value(k, continued_fractions.P), table.value(k, continued_fractions.Q)) - last
              for k in range(rows)]
    for k in range(rows - 1):
        if errors[k] != 0 and errors[k + 1] != 0:
            assert (errors[k] < 0) != (errors[k + 1] < 0)
            assert abs(errors[k + 1]) < abs(errors[k])


@settings(max_examples=200)
@given(seed=st.integers(0, 2**63 - 1))
def test_continued_fraction_of_a_quadratic_irrational(seed):
    data = number_to_expand(Prng(seed))
    if "numerator" in data:
        return
    p, d, q, count = data["P"], data["D"], data["Q"], data["terms"]
    assert math.isqrt(d) ** 2 != d and (d - p * p) % q == 0
    t, table, chart = table_for(count)
    assert continued_fractions.expand_quadratic(p, d, q, count, table, chart, t) == decimal_terms(p, d, q, count)
    for k in range(count):
        assert table.value(k, continued_fractions.BOTTOM) > 0  # Q stays positive, as the topic relies on
        assert 0 < table.value(k, continued_fractions.Q) < 2**31


def test_continued_fraction_examples():
    t, table, chart = table_for(4)
    assert continued_fractions.expand_fraction(415, 93, table, chart, t) == [4, 2, 6, 7]
    t, table, chart = table_for(7)
    assert continued_fractions.expand_quadratic(0, 19, 1, 7, table, chart, t) == [4, 2, 1, 3, 1, 2, 8]
    assert math.isclose(continued_fractions.square_root(2.0), math.sqrt(2.0), rel_tol=1e-15)


# -- Jacobi and Gauss-Seidel -----------------------------------------------------------


def exact_solution(matrix: list[list[int]], b: list[int]) -> list[Fraction] | None:
    n = len(b)
    rows = [[Fraction(v) for v in matrix[i]] + [Fraction(b[i])] for i in range(n)]
    for k in range(n):
        pivot = next((i for i in range(k, n) if rows[i][k] != 0), None)
        if pivot is None:
            return None
        rows[k], rows[pivot] = rows[pivot], rows[k]
        for i in range(n):
            if i != k:
                factor = rows[i][k] / rows[k][k]
                rows[i] = [rows[i][j] - factor * rows[k][j] for j in range(n + 1)]
    return [rows[i][n] / rows[i][i] for i in range(n)]


def solve(data: dict, max_iterations: int) -> tuple[list[int], object]:
    t = Tracer.none()
    n = len(data["b"])
    x = t.table("x", [str(i) for i in range(n)], gauss_seidel.NAMES)
    for i in range(n):
        for method in (gauss_seidel.JACOBI, gauss_seidel.GAUSS_SEIDEL):
            x.set_real(i, method, float(data["start"][i]))
    a = [[float(v) for v in row] for row in data["matrix"]]
    b = [float(v) for v in data["b"]]
    sweeps = gauss_seidel.iterate(a, b, x, t.plot("residual", gauss_seidel.NAMES), None, data["tolerance"],
                                  max_iterations, t)
    return sweeps, x


@settings(max_examples=200)
@given(seed=st.integers(0, 2**63 - 1))
def test_iteration_converges_for_diagonally_dominant_systems(seed):
    data = linear_system(Prng(seed))
    matrix = data["matrix"]
    n = len(matrix)
    if not all(2 * abs(matrix[i][i]) > sum(abs(v) for v in matrix[i]) for i in range(n)):
        return
    sweeps, x = solve(data, 500)
    exact = exact_solution(matrix, data["b"])
    assert -1 not in sweeps
    for method in (gauss_seidel.JACOBI, gauss_seidel.GAUSS_SEIDEL):
        values = [x.real_value(i, method) for i in range(n)]
        assert gauss_seidel.residual([[float(v) for v in row] for row in matrix], [float(v) for v in data["b"]],
                                     values) <= data["tolerance"]
        # A small residual means a small error, for a diagonally dominant matrix.
        assert max(abs(values[i] - float(exact[i])) for i in range(n)) <= data["tolerance"] * 10


def test_one_sweep_of_each_by_hand():
    data = {"matrix": [[4, -1, -1], [-1, 4, -1], [-1, -1, 4]], "b": [-1, 4, 9], "start": [0, 0, 0], "tolerance": 0.0}
    _, x = solve(data, 1)
    assert [x.real_value(i, gauss_seidel.JACOBI) for i in range(3)] == [-0.25, 1.0, 2.25]
    first = -1 / 4
    second = (4 + first) / 4
    third = (9 + first + second) / 4
    assert [x.real_value(i, gauss_seidel.GAUSS_SEIDEL) for i in range(3)] == [first, second, third]


def test_jacobi_fails_where_gauss_seidel_succeeds():
    data = {"matrix": [[5, 3, 3], [3, 5, 3], [3, 3, 5]], "b": [20, 22, 24], "start": [0, 0, 0], "tolerance": 0.001}
    sweeps, _ = solve(data, 60)
    assert sweeps[gauss_seidel.JACOBI] == -1 and sweeps[gauss_seidel.GAUSS_SEIDEL] > 0


# -- QR decomposition ------------------------------------------------------------------


def rank(matrix: list[list[int]]) -> int:
    rows = [[Fraction(v) for v in row] for row in matrix]
    r = 0
    for c in range(len(rows[0])):
        pivot = next((i for i in range(r, len(rows)) if rows[i][c] != 0), None)
        if pivot is None:
            continue
        rows[r], rows[pivot] = rows[pivot], rows[r]
        for i in range(len(rows)):
            if i != r:
                factor = rows[i][c] / rows[r][c]
                rows[i] = [rows[i][j] - factor * rows[r][j] for j in range(len(rows[0]))]
        r += 1
    return r


@settings(max_examples=300)
@given(seed=st.integers(0, 2**63 - 1))
def test_qr_factors_multiply_back(seed):
    matrix = matrix_to_factor(Prng(seed))["matrix"]
    m, n = len(matrix), len(matrix[0])
    t = Tracer.none()
    q = t.grid("Q", {"values": matrix})
    r = t.table("R", [str(j) for j in range(n)], [str(j) for j in range(n)])
    independent = qr_decomposition.gram_schmidt(q, r, None, t)
    assert independent == (rank(matrix) == n)
    if not independent:
        return
    product = t.table("QtQ", [str(j) for j in range(n)], [str(j) for j in range(n)])
    assert qr_decomposition.check_orthonormal(q, product) < 1e-9
    for i in range(m):
        for j in range(n):
            entry = sum(q.real_value(i, k) * r.real_value(k, j) for k in range(j + 1))
            assert math.isclose(entry, matrix[i][j], abs_tol=1e-9)
    for k in range(n):
        assert r.real_value(k, k) > 0


def test_qr_square_root_matches_the_library():
    for value in [0.0, 1e-20, 0.5, 2.0, 25.0, 12345.678, 1e12]:
        assert math.isclose(qr_decomposition.square_root(value), math.sqrt(value), rel_tol=1e-15)


# -- CORDIC ----------------------------------------------------------------------------


def test_cordic_tables():
    assert cordic.ANGLES == [round(math.atan(2.0**-i) * 2**16) for i in range(16)]
    assert cordic.QUARTER_TURN == round(math.pi / 2 * 2**16)
    expected = 1.0
    for i in range(16):
        expected /= math.sqrt(1 + 2.0 ** (-2 * i))
    assert cordic.gain(16) == round(expected * 2**16)


@settings(max_examples=300)
@given(seed=st.integers(0, 2**63 - 1))
def test_cordic_against_the_library(seed):
    data = angle_and_steps(Prng(seed))
    t = Tracer.none()
    steps = data["steps"]
    radians = math.radians(data["degrees"])
    angle = round(radians * 2**16)
    table = t.table("steps", [str(i) for i in range(steps)], ["atan", "d", "x", "y", "left"])
    cos, sin = cordic.cordic(angle, steps, data["prescale"], table, t.plane("rotation", data["plane"]),
                             t.plot("angle", ["angle left"]), t)
    # After n steps the angle left is at most atan(2^−(n−1)) < 2^−(n−1); fixed point adds a few units of 2^−16.
    bound = 2.0 ** (1 - steps) + 40 / 2**16
    assert abs(cos / 2**16 - math.cos(radians)) <= bound
    assert abs(sin / 2**16 - math.sin(radians)) <= bound


def test_generators_make_valid_inputs():
    for seed in range(200):
        prng = Prng(seed)
        data = discrete_log_problem(prng)
        assert is_prime(data["p"]) and 1 <= data["a"] < data["p"] and 1 <= data["b"] < data["p"]
        data = sieve_limit(prng)
        assert 2 <= data["n"] <= 80
