"""Bisection, the secant method, the trapezoid and Simpson's rules, Horner's method, Lagrange interpolation,
LU decomposition, power iteration, Runge-Kutta and the Box-Muller transform, each checked against an
independent reference: exact rational arithmetic, closed forms, or the standard library."""

import math
from fractions import Fraction

from hypothesis import assume, given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from topics.mathematics import (
    bisection_method,
    box_muller_transform,
    horners_method,
    lagrange_interpolation,
    lu_decomposition,
    numerical_integration,
    power_iteration,
    runge_kutta,
    secant_method,
)

PLANE = {"x_min": -1, "x_max": 1, "y_min": -1, "y_max": 1}
quarters = st.integers(-16, 16).map(lambda k: k / 4)


def expand(roots: list[float]) -> list[float]:
    """Coefficients, constant term first, of the product of (x − r) over the roots."""
    coefficients = [1.0]
    for r in roots:
        shifted = [0.0] + coefficients  # x times the polynomial
        for k in range(len(coefficients)):
            shifted[k] -= r * coefficients[k]
        coefficients = shifted
    return coefficients


# -- Bisection -----------------------------------------------------------------------


def run_bisection(coefficients, a, b, tolerance, max_steps=200):
    t = Tracer.none()
    return bisection_method.bisect(coefficients, a, b, tolerance, max_steps, t.plane("curve", PLANE), t.plot("error", ["error bound"]), t)


@given(roots=st.lists(quarters, min_size=1, max_size=3, unique=True), a=quarters, width=st.integers(1, 32))
def test_bisection_lands_within_tolerance_of_a_root_in_the_bracket(roots, a, width):
    b = a + width / 4
    coefficients = expand(roots)
    fa = bisection_method.value(coefficients, a)
    fb = bisection_method.value(coefficients, b)
    result = run_bisection(coefficients, a, b, 1e-9)
    if fa != 0.0 and fb != 0.0 and (fa < 0.0) == (fb < 0.0):
        assert result is None
        return
    assert result is not None and a <= result <= b
    # Some root in [a, b] lies within the tolerance of the answer. (Simple roots only: near a repeated root
    # rounding can give f the wrong sign.)
    assert any(abs(result - r) <= 1e-9 + 1e-12 for r in roots if a <= r <= b)


def test_bisection_refuses_a_bracket_without_a_change_of_sign():
    assert run_bisection([1.5, -3.25, 0.0, 1.0], -1.0, 3.0, 1e-6) is None


@given(n=st.integers(1, 10_000))
def test_bisection_finds_square_roots(n):
    root = run_bisection([-float(n), 0.0, 1.0], 0.0, float(n) + 1, 1e-10)
    assert root is not None and abs(root - math.sqrt(n)) <= 1e-10


# -- Secant method ---------------------------------------------------------------------


def run_secant(coefficients, x0, x1, tolerance=1e-12, max_steps=60):
    t = Tracer.none()
    chart = t.plot("accuracy", ["secant", "bisection"])
    return secant_method.secant(coefficients, x0, x1, tolerance, max_steps, t.plane("curve", PLANE), chart, t)


@given(n=st.integers(2, 10_000))
def test_secant_finds_square_roots_from_a_bracket(n):
    root = run_secant([-float(n), 0.0, 1.0], 1.0, float(n), tolerance=1e-9 * n)
    assert root is not None and math.isclose(root, math.sqrt(n), rel_tol=1e-9)


def test_secant_beats_bisection_and_stops_on_a_level_secant():
    t = Tracer.none()
    assert run_secant([-2.0, 0.0, 1.0], -1.0, 1.0) is None  # f(-1) = f(1): the secant is level
    root = run_secant([-5.0, -2.0, 0.0, 1.0], 2.0, 3.0)
    assert root is not None and abs(secant_method.value([-5.0, -2.0, 0.0, 1.0], root)) <= 1e-12
    chart = t.plot("accuracy", ["secant", "bisection"])
    assert secant_method.bisection([-5.0, -2.0, 0.0, 1.0], 2.0, 3.0, 1e-12, 8, chart) is None  # not in 8 halvings


@given(y=st.floats(1e-300, 1e300))
def test_digits_is_log10(y):
    expected = math.log10(max(y, 1e-16))
    assert math.isclose(secant_method.digits(y), expected, rel_tol=1e-12, abs_tol=1e-12)
    assert math.isclose(secant_method.digits(-y), expected, rel_tol=1e-12, abs_tol=1e-12)


# -- Trapezoid and Simpson's rules -------------------------------------------------------


def run_integration(f, a, b, max_panels):
    t = Tracer.none()
    columns = [str(n) for n in range(1, 64)]
    table = t.table("estimates", ["trapezoid", "trapezoid error", "Simpson", "Simpson error"], columns)
    return numerical_integration.integrate(f, a, b, max_panels, t.plane("curve", PLANE), table, t.plot("errors", ["trapezoid", "Simpson"]), t)


def exact_rules(coefficients, a, b, panels):
    """Composite trapezoid and Simpson sums in exact rational arithmetic."""
    a, b = Fraction(a), Fraction(b)
    h = (b - a) / panels
    ys = [sum(Fraction(c) * (a + i * h) ** k for k, c in enumerate(coefficients)) for i in range(panels + 1)]
    trapezoid = h * (ys[0] / 2 + sum(ys[1:-1]) + ys[-1] / 2)
    simpson = h / 3 * (ys[0] + ys[-1] + sum((4 if i % 2 else 2) * ys[i] for i in range(1, panels)))
    return trapezoid, simpson


@given(
    coefficients=st.lists(st.integers(-5, 5), min_size=1, max_size=6),
    a=quarters,
    width=st.integers(1, 16),
    halvings=st.integers(1, 5),
)
def test_rules_match_exact_arithmetic(coefficients, a, width, halvings):
    b = a + width / 4
    panels = 2**halvings
    f = numerical_integration.Function("polynomial", [float(c) for c in coefficients])
    trapezoid, simpson = run_integration(f, a, b, panels)
    exact_trapezoid, exact_simpson = exact_rules(coefficients, a, b, panels)
    assert math.isclose(trapezoid, float(exact_trapezoid), rel_tol=1e-9, abs_tol=1e-9)
    assert math.isclose(simpson, float(exact_simpson), rel_tol=1e-9, abs_tol=1e-9)
    antiderivative = sum(Fraction(c, k + 1) * (Fraction(b) ** (k + 1) - Fraction(a) ** (k + 1)) for k, c in enumerate(coefficients))
    assert math.isclose(f.exact_integral(a, b), float(antiderivative), rel_tol=1e-9, abs_tol=1e-9)
    if len(coefficients) <= 4:  # Simpson's rule is exact for cubics
        assert exact_simpson == antiderivative


def test_errors_shrink_by_four_and_by_sixteen():
    f = numerical_integration.Function("sine", [])
    errors = []
    for panels in (8, 16):
        trapezoid, simpson = run_integration(f, 0.0, math.pi, panels)
        errors.append((abs(trapezoid - 2.0), abs(simpson - 2.0)))
    assert 3.9 < errors[0][0] / errors[1][0] < 4.1
    assert 15.5 < errors[0][1] / errors[1][1] < 16.5


# -- Horner's method -------------------------------------------------------------------


def run_horner(coefficients, x):
    t = Tracer.none()
    array = t.array("coefficients", coefficients)
    division = t.table("division", ["carried", "running value"], [str(i) for i in range(len(coefficients))])
    value = horners_method.horner(array, x, division, t)
    return value, [division.value(1, i) for i in range(len(coefficients))]


@given(coefficients=st.lists(st.integers(-20, 20), min_size=1, max_size=8), x=st.integers(-5, 5))
def test_horner_evaluates_and_divides(coefficients, x):
    value, running = run_horner(coefficients, x)
    n = len(coefficients)
    assert value == sum(c * x ** (n - 1 - i) for i, c in enumerate(coefficients))
    # p(t) = q(t)·(t − x) + p(x), checked at several t: the running values are the quotient and remainder.
    quotient = running[:-1]
    for probe in range(-3, 4):
        q = sum(c * probe ** (len(quotient) - 1 - i) for i, c in enumerate(quotient))
        p = sum(c * probe ** (n - 1 - i) for i, c in enumerate(coefficients))
        assert p == q * (probe - x) + running[-1]


def test_horner_reads_decimal_digits():
    assert run_horner([4, 0, 9, 6], 10)[0] == 4096
    assert horners_method.divisor(-2) == "x + 2" and horners_method.divisor(3) == "x − 3"


# -- Lagrange interpolation --------------------------------------------------------------


@given(
    coefficients=st.lists(st.integers(-3, 3), min_size=1, max_size=6),
    extra=st.integers(0, 2),
    probe=st.integers(-8, 8),
)
def test_interpolation_reproduces_a_polynomial_of_lower_degree(coefficients, extra, probe):
    count = len(coefficients) + extra
    xs = [float(x) for x in range(-(count // 2), count - count // 2)]
    ys = [sum(c * x**k for k, c in enumerate(coefficients)) for x in xs]
    t = Tracer.none()
    plane = t.plane("plane", PLANE)
    nodes = [plane.add(x, y) for x, y in zip(xs, ys)]
    samples = xs + [probe / 4]
    curve = lagrange_interpolation.interpolate(xs, ys, samples, plane, nodes)
    for k, x in enumerate(samples):
        assert math.isclose(curve[k], sum(c * x**j for j, c in enumerate(coefficients)), rel_tol=1e-9, abs_tol=1e-9)


@given(xs=st.lists(st.integers(-20, 20), min_size=1, max_size=8, unique=True))
def test_basis_is_one_at_its_node_and_zero_at_the_others(xs):
    points = [x / 4 for x in xs]
    for i in range(len(points)):
        for j in range(len(points)):
            assert lagrange_interpolation.basis(points, i, points[j]) == (1.0 if i == j else 0.0)


def test_chebyshev_points_tame_runge():
    def largest_error(nodes):
        ys = [lagrange_interpolation.runge(x) for x in nodes]
        t = Tracer.none()
        plane = t.plane("plane", PLANE)
        samples = [-1 + k / 100 for k in range(201)]
        curve = lagrange_interpolation.interpolate(nodes, ys, samples, plane, [plane.add(x, 0.0) for x in nodes])
        return max(abs(curve[k] - lagrange_interpolation.runge(x)) for k, x in enumerate(samples))

    equal = [-1 + 2 * k / 10 for k in range(11)]
    chebyshev = [-math.cos((2 * k + 1) * math.pi / 22) for k in range(11)]
    assert largest_error(equal) > 1.9
    assert largest_error(chebyshev) < 0.2


# -- LU decomposition --------------------------------------------------------------------


def rational_determinant(matrix):
    m = [[Fraction(v) for v in row] for row in matrix]
    n = len(m)
    det = Fraction(1)
    for k in range(n):
        pivot = next((i for i in range(k, n) if m[i][k] != 0), None)
        if pivot is None:
            return Fraction(0)
        if pivot != k:
            m[k], m[pivot] = m[pivot], m[k]
            det = -det
        det *= m[k][k]
        for i in range(k + 1, n):
            factor = m[i][k] / m[k][k]
            for j in range(k, n):
                m[i][j] -= factor * m[k][j]
    return det


@given(st.integers(1, 5).flatmap(lambda n: st.tuples(
    st.lists(st.lists(st.integers(-9, 9), min_size=n, max_size=n), min_size=n, max_size=n),
    st.lists(st.integers(-20, 20), min_size=n, max_size=n),
)))
def test_lu_factors_and_solves(system):
    matrix, b = system
    n = len(matrix)
    labels = [str(i) for i in range(n)]
    t = Tracer.none()
    u = t.grid("U", {"values": matrix})
    l = t.table("L", labels, labels)
    order = t.array("order", [i + 1 for i in range(n)])
    vectors = t.table("vectors", labels, ["b", "Pb", "y", "x"])
    for i in range(n):
        vectors.set_real(i, 0, float(b[i]))
    det = rational_determinant(matrix)
    factored = lu_decomposition.decompose(u, l, order, t)
    if not factored:
        assert abs(det) < 1e-6 or det == 0
        return
    assume(abs(det) > 1e-6)
    rows = [order.peek(i) - 1 for i in range(n)]
    assert sorted(rows) == list(range(n))
    for i in range(n):  # PA = LU
        for j in range(n):
            product = sum(l.real_value(i, k) * u.real_value(k, j) for k in range(n))
            assert math.isclose(product, matrix[rows[i]][j], rel_tol=1e-9, abs_tol=1e-9)
            if j > i:
                assert l.real_value(i, j) == 0.0
            if j < i:
                assert u.real_value(i, j) == 0.0
    x = lu_decomposition.solve(u, l, order, vectors)
    for i in range(n):
        assert math.isclose(sum(matrix[i][j] * x[j] for j in range(n)), b[i], rel_tol=1e-6, abs_tol=1e-6)


# -- Power iteration ---------------------------------------------------------------------


@given(a=st.integers(-12, 12), b=st.integers(-12, 12), d=st.integers(-12, 12), start=st.tuples(quarters, quarters))
def test_power_iteration_finds_the_dominant_eigenvalue_of_a_symmetric_matrix(a, b, d, start):
    # Closed form for [[a, b], [b, d]]: (a + d)/2 ± sqrt(((a − d)/2)² + b²).
    middle = (a + d) / 2
    radius = math.sqrt(((a - d) / 2) ** 2 + b * b)
    big, small = middle + radius, middle - radius
    assume(start != (0.0, 0.0))
    dominant, weaker = (big, small) if abs(big) > abs(small) else (small, big)
    # A clear winner, so that 400 steps are plenty: the error shrinks by |weaker / dominant| a step,
    # and 0.9 ** 400 is far below the tolerance where 0.94 ** 400 is not.
    assume(abs(weaker) < 0.9 * abs(dominant))
    # The start must have some part along the dominant eigenvector, which is perpendicular to the other one.
    other = (b, weaker - a) if b != 0 or weaker != a else (weaker - d, b)
    if other == (0, 0):
        other = (1.0, 0.0) if abs(a) <= abs(d) else (0.0, 1.0)
    assume(abs(start[0] * other[1] - start[1] * other[0]) > 0.1 * math.hypot(*other))
    t = Tracer.none()
    matrix = t.grid("A", {"values": [[a, b], [b, d]]})
    result = power_iteration.power_iteration(matrix, start[0], start[1], 1e-12, 400, t.plane("vectors", PLANE), t.plot("estimates", ["Rayleigh quotient"]), t)
    if dominant == 0:
        return
    assert result is not None and math.isclose(result, dominant, rel_tol=1e-9, abs_tol=1e-9)


def test_power_iteration_is_stuck_when_the_start_misses_the_dominant_eigenvector():
    t = Tracer.none()
    matrix = t.grid("A", {"values": [[2, 1], [1, 2]]})
    result = power_iteration.power_iteration(matrix, 1.0, -1.0, 1e-6, 30, t.plane("vectors", PLANE), t.plot("estimates", ["Rayleigh quotient"]), t)
    assert result is not None and math.isclose(result, 1.0)  # the smaller eigenvalue, not 3


# -- Runge-Kutta -------------------------------------------------------------------------


@given(rate=quarters, y0=quarters, steps=st.integers(1, 12), h=st.sampled_from([0.125, 0.25, 0.5]))
def test_euler_and_rk4_match_their_closed_forms_on_linear_growth(rate, y0, steps, h):
    f = runge_kutta.Equation("exponential", rate, 0.0, y0)
    t = Tracer.none()
    by_euler, by_rk4 = runge_kutta.solve(f, h, steps, t.plane("solution", PLANE), t.plot("errors", ["Euler", "RK4"]), t)
    z = h * rate
    # On y′ = r·y each Euler step multiplies by 1 + z and each RK4 step by the Taylor polynomial of e^z to degree 4.
    assert math.isclose(by_euler, y0 * (1 + z) ** steps, rel_tol=1e-9, abs_tol=1e-9)
    assert math.isclose(by_rk4, y0 * (1 + z + z**2 / 2 + z**3 / 6 + z**4 / 24) ** steps, rel_tol=1e-9, abs_tol=1e-9)
    assert math.isclose(f.exact(steps * h), y0 * math.exp(rate * steps * h), rel_tol=1e-12, abs_tol=1e-12)


def test_halving_the_step_divides_rk4_error_by_about_sixteen():
    f = runge_kutta.Equation("logistic", 2.0, 0.0, 0.05)
    errors = []
    for h, steps in ((0.25, 16), (0.125, 32)):
        t = Tracer.none()
        by_euler, by_rk4 = runge_kutta.solve(f, h, steps, t.plane("solution", PLANE), t.plot("errors", ["Euler", "RK4"]), t)
        errors.append((abs(by_euler - f.exact(4.0)), abs(by_rk4 - f.exact(4.0))))
    assert 1.5 < errors[0][0] / errors[1][0] < 2.5
    assert 12 < errors[0][1] / errors[1][1] < 20
    exact = 0.05 * math.exp(8.0) / (1 - 0.05 + 0.05 * math.exp(8.0))
    assert math.isclose(f.exact(4.0), exact, rel_tol=1e-12)


# -- Box-Muller transform ----------------------------------------------------------------


@given(u1=st.floats(1e-12, 1.0), u2=st.floats(0.0, 0.999999))
def test_box_muller_is_polar_coordinates(u1, u2):
    z0, z1 = box_muller_transform.box_muller(u1, u2)
    assert math.isclose(z0 * z0 + z1 * z1, -2 * math.log(u1), rel_tol=1e-9, abs_tol=1e-12)
    if z0 * z0 + z1 * z1 > 1e-6:
        angle = math.atan2(z1, z0) % (2 * math.pi)
        turn = abs(angle - 2 * math.pi * u2)
        assert min(turn, 2 * math.pi - turn) < 1e-9


@given(pairs=st.integers(1, 60), seed=st.integers(0, 2**63 - 1))
def test_histogram_counts_every_sample_in_its_bin(pairs, seed):
    t = Tracer.none()
    histogram = t.array("histogram", [0] * 12)
    values = box_muller_transform.sample(pairs, Prng(seed), t.plane("u", PLANE), t.plane("z", PLANE), histogram, t)
    assert len(values) == 2 * pairs
    expected = [0] * 12
    for z in values:
        if -3 <= z < 3:
            expected[min(int((z + 3) * 2), 11)] += 1
    assert histogram.to_list() == expected


def test_samples_have_mean_zero_and_variance_one():
    t = Tracer.none()
    histogram = t.array("histogram", [0] * 12)
    values = box_muller_transform.sample(20_000, Prng(7), t.plane("u", PLANE), t.plane("z", PLANE), histogram, t)
    mean = sum(values) / len(values)
    variance = sum((z - mean) ** 2 for z in values) / len(values)
    assert abs(mean) < 0.03 and abs(variance - 1) < 0.03
