"""Random inputs for the numerical-methods topics: root finding, quadrature, interpolation, linear algebra,
differential equations and the Box-Muller transform. Numbers are whole or quarters, so the inputs are
exact in binary and every language reads the same values."""

from algoviz import Prng

from . import generator


def between(prng: Prng, low: int, high: int) -> int:
    """A whole number from low to high inclusive."""
    return low + prng.next_int(high - low + 1)


def quarter(prng: Prng, low: int, high: int) -> float:
    """A multiple of 0.25 from low to high inclusive."""
    return between(prng, low * 4, high * 4) / 4


def polynomial(prng: Prng, max_degree: int) -> list[int]:
    """Small whole coefficients, constant term first, with a nonzero leading one."""
    degree = between(prng, 1, max_degree)
    coefficients = [between(prng, -9, 9) for _ in range(degree)]
    coefficients.append(between(prng, 1, 3) * (1 if prng.next_int(2) == 0 else -1))
    return coefficients


def curve_plane(prng: Prng) -> dict:
    return {"x_min": -5, "x_max": 5, "y_min": -between(prng, 5, 60), "y_max": between(prng, 5, 60)}


@generator("mathematics/bisection-method")
def polynomial_and_bracket(prng: Prng) -> dict:
    """Any bracket: sometimes it has a change of sign, sometimes not, sometimes an end is a root."""
    coefficients = polynomial(prng, 3)
    a = quarter(prng, -4, 3)
    b = a + quarter(prng, 1, 4)
    return {
        "coefficients": coefficients,
        "a": a,
        "b": b,
        "tolerance": [1e-2, 1e-4, 1e-6][prng.next_int(3)],
        "max_steps": prng.next_int(25),
        "plane": curve_plane(prng),
    }


@generator("mathematics/secant-method")
def polynomial_and_starts(prng: Prng) -> dict:
    """Two different starts, which may or may not bracket a root, and sometimes the same height."""
    coefficients = polynomial(prng, 3)
    x0 = quarter(prng, -4, 4)
    x1 = quarter(prng, -4, 4)
    if x1 == x0:
        x1 = x0 + 0.5
    if prng.next_int(6) == 0:  # an even function at symmetric starts: a level secant
        coefficients = [between(prng, -9, 9), 0, 1]
        x1 = -x0 if x0 != 0 else 1.0
        x0 = -x1
    return {
        "coefficients": coefficients,
        "x0": x0,
        "x1": x1,
        "tolerance": [1e-6, 1e-10][prng.next_int(2)],
        "max_steps": prng.next_int(13),
        "bisection_steps": prng.next_int(31),
        "plane": curve_plane(prng),
    }


@generator("mathematics/numerical-integration")
def function_and_interval(prng: Prng) -> dict:
    a = quarter(prng, -3, 2)
    b = a + quarter(prng, 1, 3)
    data = {
        "function": "sine",
        "a": a,
        "b": b,
        "max_panels": 2 ** between(prng, 1, 5),
        "plane": {"x_min": a - 0.5, "x_max": b + 0.5, "y_min": -between(prng, 1, 30), "y_max": between(prng, 1, 30)},
    }
    if prng.next_int(3) != 0:
        data["function"] = "polynomial"
        data["coefficients"] = [between(prng, -5, 5) for _ in range(between(prng, 1, 6))]
    return data


@generator("mathematics/horners-method")
def coefficients_and_x(prng: Prng) -> dict:
    """Up to degree 7 with x from -5 to 5, so every running value fits in 32 bits; sometimes x is a root."""
    count = between(prng, 1, 8)
    coefficients = [between(prng, -20, 20) for _ in range(count)]
    x = between(prng, -5, 5)
    if count >= 2 and prng.next_int(4) == 0:  # make x a root: adjust the constant term
        value = 0
        for c in coefficients[:-1]:
            value = value * x + c
        coefficients[-1] = -value * x
    return {"coefficients": coefficients, "x": x}


@generator("mathematics/lagrange-interpolation")
def points_or_runge(prng: Prng) -> dict:
    if prng.next_int(3) == 0:
        return {
            "nodes": between(prng, 2, 13),
            "spacing": ["equal", "chebyshev"][prng.next_int(2)],
            "plane": {"x_min": -1.05, "x_max": 1.05, "y_min": -1, "y_max": 2},
        }
    xs = list(range(-8, 9))
    prng.shuffle(xs)
    chosen = sorted(xs[: between(prng, 1, 8)])
    return {
        "points": [[x / 2, quarter(prng, -3, 3)] for x in chosen],
        "plane": {"x_min": -4.5, "x_max": 4.5, "y_min": -5, "y_max": 5},
    }


@generator("mathematics/lu-decomposition")
def matrix_and_right_side(prng: Prng) -> dict:
    """Small whole entries; one time in four a row is a multiple of another, so the matrix is singular."""
    n = between(prng, 1, 5)
    matrix = [[between(prng, -9, 9) for _ in range(n)] for _ in range(n)]
    if n >= 2 and prng.next_int(4) == 0:
        source = prng.next_int(n)
        target = (source + 1 + prng.next_int(n - 1)) % n
        factor = between(prng, -2, 2)
        matrix[target] = [factor * v for v in matrix[source]]
    return {"matrix": matrix, "b": [between(prng, -20, 20) for _ in range(n)]}


@generator("mathematics/power-iteration")
def matrix_and_start(prng: Prng) -> dict:
    matrix = [[quarter(prng, -3, 3) for _ in range(2)] for _ in range(2)]
    if prng.next_int(2) == 0:
        matrix[1][0] = matrix[0][1]  # symmetric: real eigenvalues and perpendicular eigenvectors
    start = [quarter(prng, -2, 2), quarter(prng, -2, 2)]
    if start == [0.0, 0.0]:
        start = [1, 0]
    return {
        "matrix": matrix,
        "start": start,
        "tolerance": [1e-3, 1e-6][prng.next_int(2)],
        "max_steps": between(prng, 1, 30),
        "plane": {"x_min": -6, "x_max": 6, "y_min": -6, "y_max": 6},
    }


@generator("mathematics/runge-kutta")
def equation_and_step(prng: Prng) -> dict:
    """Steps small enough that h·rate stays within 1.5, so nothing overflows."""
    step = [0.125, 0.25, 0.5][prng.next_int(3)]
    if prng.next_int(2) == 0:
        equation, rate, y0 = "exponential", quarter(prng, -3, 3), quarter(prng, -2, 2)
    else:
        equation, rate, y0 = "logistic", quarter(prng, 1, 3), between(prng, 1, 15) / 16
    if abs(rate) * step > 1.5:
        step = 0.125
    return {
        "equation": equation,
        "rate": rate,
        "t0": quarter(prng, -1, 1),
        "y0": y0,
        "step": step,
        "steps": between(prng, 1, 10),
        "plane": {"x_min": -2, "x_max": 6, "y_min": -5, "y_max": 5},
    }


@generator("mathematics/box-muller-transform")
def pairs_and_seed(prng: Prng) -> dict:
    return {"pairs": between(prng, 1, 40), "seed": prng.next_int(1_000_000)}
