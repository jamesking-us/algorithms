"""CORDIC: compute the cosine and sine of an angle with nothing but shifts, additions and a small table.

Rotate the vector (1, 0) towards the angle in steps of ±atan(2^−i), for i = 0, 1, 2, ... A rotation by
atan(2^−i) multiplies by cos(atan(2^−i)) and adds 2^−i times the swapped vector; leave out the cosine
factor and what remains is a shift and an add. Each step turns whichever way reduces the angle still
to go. The steps skipped the same factor every time, so at the end the vector is too long by a known
gain, 1/K ≈ 1.6468, and one multiplication by K puts it back on the unit circle.

Numbers are fixed point, as in hardware: whole numbers in units of 2^−16.
"""

from algoviz import TracedGrid, TracedPlane, TracedPlot, Tracer, fmath

BITS = 16
ONE = 1 << BITS  # 1.0 in fixed point
# atan(2^−i) in units of 2^−16 radians, for i = 0 .. 15: the table a CORDIC unit keeps in ROM.
ANGLES = [51472, 30386, 16055, 8150, 4091, 2047, 1024, 512, 256, 128, 64, 32, 16, 8, 4, 2]
QUARTER_TURN = 102944  # π/2 in units of 2^−16
ATAN, D, X, Y, LEFT = range(5)  # the columns of the steps table


def square_root(value: float) -> float:
    """The square root by Newton's iteration.

    Written out, with a fixed number of steps, so that all four languages of this site compute
    exactly the same digits. In your own code, call the library's sqrt."""
    if value <= 0.0:
        return 0.0
    root = (value + 1.0) / 2.0  # never below the true root
    for _ in range(60):
        root = (root + value / root) / 2.0
    return root


def gain(steps: int) -> int:
    """K = the product of cos(atan(2^−i)) = 1/√(1 + 2^−2i) over the steps, in fixed point."""
    k = 1.0
    scale = 1.0
    for _ in range(steps):
        k /= square_root(1.0 + scale * scale)
        scale /= 2.0
    return int(k * ONE + 0.5)


def degrees(angle: int) -> float:
    """A fixed-point angle in radians, in degrees."""
    return angle / ONE * 180.0 / fmath.PI


def cordic(angle: int, steps: int, prescale: bool, table: TracedGrid, plane: TracedPlane, chart: TracedPlot,
           t: Tracer) -> tuple[int, int]:
    """Return (cos, sin) of the fixed-point angle, in fixed point. |angle| must be at most π.

    With prescale the vector starts at (K, 0) instead of (1, 0), as in hardware, and comes out the right
    length without the final multiplication."""
    k = gain(steps)
    t.set("K", k / ONE)
    x = k if prescale else ONE
    y = 0
    z = angle  # the angle still to turn
    # The steps can turn at most about 99.9°: reach the rest of the circle with an exact quarter turn first.
    if z > QUARTER_TURN:
        x, y = -y, x
        z -= QUARTER_TURN
        t.note("More than 90° to go: turn a quarter first, which only swaps x and y")
    elif z < -QUARTER_TURN:
        x, y = y, -x
        z += QUARTER_TURN
        t.note("More than 90° the other way: turn a quarter first, which only swaps x and y")
    tip = plane.add(x / ONE, y / ONE, label="start")
    plane.path("vector", [(0.0, 0.0), (x / ONE, y / ONE)], state="active")
    chart.add("angle left", 0, degrees(z))
    for i in range(steps):
        d = 1 if z >= 0 else -1  # turn towards the target
        table.set_real(i, ATAN, degrees(ANGLES[i]))
        table.set(i, D, d)
        x, y = x - d * (y >> i), y + d * (x >> i)  # rotate by d·atan(2^−i) and stretch by √(1 + 2^−2i)
        z -= d * ANGLES[i]
        table.set_real(i, X, x / ONE)
        table.set_real(i, Y, y / ONE)
        table.set_real(i, LEFT, degrees(z))
        chart.add("angle left", i + 1, degrees(z))
        plane.mark(tip, "visited")
        tip = plane.add(x / ONE, y / ONE, label=str(i + 1))
        plane.path("vector", [(0.0, 0.0), (x / ONE, y / ONE)], state="active")
    if not prescale:
        t.set("length", square_root((x / ONE) * (x / ONE) + (y / ONE) * (y / ONE)))
        x = (x * k) >> BITS  # undo the stretching of all the steps at once
        y = (y * k) >> BITS
        t.note("Multiply by K to undo the stretch of every step: the vector returns to the unit circle")
    else:
        t.note("The vector started K long, so the stretch of the steps has brought it to the unit circle")
    plane.mark(tip, "visited")
    tip = plane.add(x / ONE, y / ONE, label="cos, sin", shape="diamond")
    plane.mark(tip, "path")
    plane.path("vector", [(0.0, 0.0), (x / ONE, y / ONE)], state="path")
    t.set("cos", x / ONE)
    t.set("sin", y / ONE)
    return x, y


def unit_circle(segments: int) -> list[tuple[float, float]]:
    """Points around the circle of radius 1, where the answer lies."""
    circle = []
    for k in range(segments):
        angle = 2.0 * fmath.PI * k / segments
        circle.append((fmath.cos(angle), fmath.sin(angle)))
    return circle


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Vector")
    t.legend("path", "Result")
    steps = input["steps"]
    radians = input["degrees"] * fmath.PI / 180.0
    angle = int(radians * ONE + 0.5) if radians >= 0 else -int(-radians * ONE + 0.5)
    t.set("angle", input["degrees"])
    plane = t.plane("rotation", input["plane"])
    plane.path("unit circle", unit_circle(48), closed=True)
    plane.path("target", [(0.0, 0.0), (1.2 * fmath.cos(radians), 1.2 * fmath.sin(radians))])
    table = t.table("steps", [str(i) for i in range(steps)], ["atan 2^-i (°)", "d", "x", "y", "angle left (°)"])
    chart = t.plot("angle", ["angle left"], "step", "degrees")
    cordic(angle, steps, input.get("prescale", False), table, plane, chart, t)
