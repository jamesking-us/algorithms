"""Elementary functions that give the same bits in every language.

The standard `exp`, `log`, `sin`, `cos` and `tanh` are allowed to differ in the last digit
between languages and platforms, and a single different digit can change which way a
randomized algorithm goes. These versions use only +, -, * and /, which IEEE 754 defines
exactly, in the same order in all four tracer libraries, so they always agree. They are
accurate to about 15 significant digits, which is plenty for teaching.

Square root, floor, abs, min and max are exact everywhere: use the language's own.
"""

import math

_LN2_HI = 0.6931471803691238
_LN2_LO = 1.9082149292705877e-10
_INV_LN2 = 1.4426950408889634
_PIO2_HI = 1.5707963267341256
_PIO2_LO = 6.077100506506192e-11
_TWO_OVER_PI = 0.6366197723675814
_SQRT2 = 1.4142135623730951
_SQRT_HALF = 0.7071067811865476

PI = 3.141592653589793


def exp(x: float) -> float:
    if x > 709.0:
        x = 709.0
    if x < -745.0:
        return 0.0
    k = math.floor(x * _INV_LN2 + 0.5)
    r = (x - k * _LN2_HI) - k * _LN2_LO
    p = 1.0
    for n in range(13, 0, -1):
        p = 1.0 + r * p / n
    while k > 0:
        p *= 2.0
        k -= 1
    while k < 0:
        p *= 0.5
        k += 1
    return p


def log(x: float) -> float:
    """Natural logarithm. `x` must be positive."""
    k = 0
    while x >= _SQRT2:
        x *= 0.5
        k += 1
    while x < _SQRT_HALF:
        x *= 2.0
        k -= 1
    s = (x - 1.0) / (x + 1.0)
    s2 = s * s
    p = 0.0
    for n in range(21, 1, -2):
        p = (p + 1.0 / n) * s2
    return k * _LN2_HI + (2.0 * s * (1.0 + p) + k * _LN2_LO)


def _reduce(x: float) -> tuple[int, float]:
    """Write x as k * pi/2 + r with r in [-pi/4, pi/4]; return k mod 4 and r."""
    k = math.floor(x * _TWO_OVER_PI + 0.5)
    r = (x - k * _PIO2_HI) - k * _PIO2_LO
    return ((k % 4) + 4) % 4, r


def _sin_small(r: float) -> float:
    r2 = r * r
    p = 1.0
    for n in range(15, 1, -2):
        p = 1.0 - r2 * p / ((n - 1) * n)
    return r * p


def _cos_small(r: float) -> float:
    r2 = r * r
    p = 1.0
    for n in range(16, 0, -2):
        p = 1.0 - r2 * p / ((n - 1) * n)
    return p


def sin(x: float) -> float:
    quadrant, r = _reduce(x)
    if quadrant == 0:
        return _sin_small(r)
    if quadrant == 1:
        return _cos_small(r)
    if quadrant == 2:
        return -_sin_small(r)
    return -_cos_small(r)


def cos(x: float) -> float:
    quadrant, r = _reduce(x)
    if quadrant == 0:
        return _cos_small(r)
    if quadrant == 1:
        return -_sin_small(r)
    if quadrant == 2:
        return -_cos_small(r)
    return _sin_small(r)


def tanh(x: float) -> float:
    if x > 20.0:
        return 1.0
    if x < -20.0:
        return -1.0
    if -1.0 < x < 1.0:
        # Near zero, sinh / cosh from their series; the formula below would lose digits.
        x2 = x * x
        s = 1.0
        c = 1.0
        for n in range(19, 1, -2):
            s = 1.0 + x2 * s / ((n - 1) * n)
            c = 1.0 + x2 * c / ((n - 2) * (n - 1))
        return x * s / c
    e = exp(2.0 * x)
    return (e - 1.0) / (e + 1.0)


def sigmoid(x: float) -> float:
    """The logistic function 1 / (1 + e^-x)."""
    return 1.0 / (1.0 + exp(-x))
