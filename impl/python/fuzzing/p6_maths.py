"""Generators for the linear sieve, baby-step giant-step, continued fractions, Jacobi and Gauss-Seidel
iteration, QR decomposition and CORDIC."""

from algoviz import Prng

from . import generator


def between(prng: Prng, low: int, high: int) -> int:
    """A whole number from low to high inclusive."""
    return low + prng.next_int(high - low + 1)


def is_prime(n: int) -> bool:
    """Trial division: fine for the numbers these generators make."""
    if n < 2:
        return False
    d = 2
    while d * d <= n:
        if n % d == 0:
            return False
        d += 1
    return True


@generator("mathematics/linear-sieve")
def sieve_limit(prng: Prng) -> dict:
    """A limit from 2 to 80, rows of 4 to 12 numbers, and sometimes the comparison with Eratosthenes."""
    return {"n": between(prng, 2, 80), "columns": between(prng, 4, 12), "compare": prng.next_int(2) == 0}


@generator("mathematics/baby-step-giant-step")
def discrete_log_problem(prng: Prng) -> dict:
    """A prime below 400, a base and a target from 1 to p − 1 (often a power of the base), and 1 to 11 buckets."""
    p = between(prng, 2, 400)
    while not is_prime(p):
        p += 1
    a = between(prng, 1, p - 1)
    if prng.next_int(2) == 0:
        b = pow(a, prng.next_int(p), p)  # surely solvable
    else:
        b = between(prng, 1, p - 1)
    return {"a": a, "b": b, "p": p, "buckets": between(prng, 1, 11)}


def convergents_fit(terms: list[int]) -> bool:
    """Whether every convergent's numerator and denominator stays below 2^31."""
    p_before, p_two, q_before, q_two = 1, 0, 0, 1
    for a in terms:
        p_before, p_two = a * p_before + p_two, p_before
        q_before, q_two = a * q_before + q_two, q_before
        if p_before >= 2**31 or q_before >= 2**31:
            return False
    return True


def quadratic_terms(p: int, d: int, q: int, count: int) -> list[int]:
    """The first count terms of (p + √d)/q, by the same recurrence as the topic."""
    s = 0
    while (s + 1) * (s + 1) <= d:
        s += 1
    terms = []
    for _ in range(count):
        a = (p + s) // q
        terms.append(a)
        p = a * q - p
        q = (d - p * p) // q
    return terms


@generator("mathematics/continued-fractions")
def number_to_expand(prng: Prng) -> dict:
    """A fraction with numerator and denominator up to a million; or √d, or a reduced (p + √d)/q, with d up to 2000."""
    if prng.next_int(2) == 0:
        return {"numerator": between(prng, 1, 1_000_000), "denominator": between(prng, 1, 1_000_000)}
    d = between(prng, 2, 2000)
    s = 0
    while (s + 1) * (s + 1) <= d:
        s += 1
    if s * s == d:
        d += 1  # never a perfect square: s² + 1 is not one
    s = 0
    while (s + 1) * (s + 1) <= d:
        s += 1
    p, q = 0, 1
    if prng.next_int(2) == 0:
        # Reduced: 0 ≤ p ≤ s and s − p < q ≤ p + s, with q dividing d − p².
        p = prng.next_int(s + 1)
        choices = [c for c in range(max(1, s - p + 1), p + s + 1) if (d - p * p) % c == 0]
        if choices:
            q = choices[prng.next_int(len(choices))]
        else:
            p, q = 0, 1
    count = between(prng, 1, 14)
    while count > 1 and not convergents_fit(quadratic_terms(p, d, q, count)):
        count -= 1
    return {"P": p, "D": d, "Q": q, "terms": count}


@generator("mathematics/gauss-seidel")
def linear_system(prng: Prng) -> dict:
    """Two to four equations with small whole coefficients and a nonzero diagonal, often diagonally dominant;
    a plane for two unknowns."""
    n = between(prng, 2, 4)
    dominant = prng.next_int(3) != 0
    matrix = []
    for i in range(n):
        row = [between(prng, -4, 4) for _ in range(n)]
        if dominant:
            size = sum(abs(row[j]) for j in range(n) if j != i) + between(prng, 1, 4)
            row[i] = size if prng.next_int(2) == 0 else -size
        elif row[i] == 0:
            row[i] = between(prng, 1, 4)
        matrix.append(row)
    data = {
        "matrix": matrix,
        "b": [between(prng, -10, 10) for _ in range(n)],
        "start": [between(prng, -3, 3) for _ in range(n)],
        "tolerance": [0.01, 0.001, 0.0001][prng.next_int(3)],
        "max_iterations": between(prng, 1, 12),
    }
    if n == 2 and prng.next_int(2) == 0:
        data["plane"] = {"x_min": -5, "x_max": 5, "y_min": -5, "y_max": 5, "x_label": "x1", "y_label": "x2"}
    return data


@generator("mathematics/qr-decomposition")
def matrix_to_factor(prng: Prng) -> dict:
    """One to five rows and at most as many columns, with entries from −9 to 9; sometimes a column repeats a
    multiple of an earlier one; a plane for two rows."""
    m = between(prng, 1, 5)
    n = between(prng, 1, m)
    matrix = [[between(prng, -9, 9) for _ in range(n)] for _ in range(m)]
    if n >= 2 and prng.next_int(3) == 0:
        source = prng.next_int(n - 1)
        target = between(prng, source + 1, n - 1)
        factor = between(prng, -3, 3)
        for row in matrix:
            row[target] = factor * row[source]
    data = {"matrix": matrix}
    if m == 2 and prng.next_int(2) == 0:
        data["plane"] = {"x_min": -15, "x_max": 15, "y_min": -15, "y_max": 15}
    return data


@generator("mathematics/cordic")
def angle_and_steps(prng: Prng) -> dict:
    """An angle from −180° to 180° in quarter degrees, 1 to 16 steps, with or without starting from (K, 0)."""
    return {
        "degrees": between(prng, -720, 720) / 4,
        "steps": between(prng, 1, 16),
        "prescale": prng.next_int(2) == 0,
        "plane": {"x_min": -1.8, "x_max": 1.8, "y_min": -1.8, "y_max": 1.8, "x_label": "x", "y_label": "y"},
    }
