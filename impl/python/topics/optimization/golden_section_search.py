"""Golden-section search: shrink a bracket around the minimum of a one-dimensional function, one new evaluation per step."""

from algoviz import TracedPlane, TracedPlot, Tracer

# 1/φ, where φ = (1 + √5) / 2 is the golden ratio. It is the one share of the bracket for
# which the interior point that survives a step sits exactly where the next step needs it.
INV_PHI = 0.6180339887498949


def value(coefficients: list[float], x: float) -> float:
    """The polynomial c0 + c1·x + c2·x² + ..., evaluated from the highest power down (Horner's rule)."""
    total = 0.0
    for k in range(len(coefficients) - 1, -1, -1):
        total = total * x + coefficients[k]
    return total


def golden_section_search(
    plane: TracedPlane, chart: TracedPlot, t: Tracer, coefficients: list[float], a: float, b: float,
    tolerance: float, max_steps: int,
) -> float:
    """Shrink [a, b] until it is narrower than the tolerance. Return its midpoint."""
    baseline = plane.y_min()
    left = plane.add(a, baseline, label="a", shape="diamond")
    right = plane.add(b, baseline, label="b", shape="diamond")
    plane.path("bracket", [(a, baseline), (b, baseline)], state="frontier")
    # Two interior points, each the golden share of the bracket in from one end.
    c = b - INV_PHI * (b - a)
    d = a + INV_PHI * (b - a)
    fc = value(coefficients, c)
    fd = value(coefficients, d)
    inner_c = plane.add(c, fc, label="c")
    plane.probe(inner_c)
    inner_d = plane.add(d, fd, label="d")
    plane.probe(inner_d)
    evaluations = 2
    t.set("evaluations", evaluations)
    chart.add("width", 0, b - a)

    for step in range(1, max_steps + 1):
        if b - a < tolerance:
            break
        t.set("step", step)
        plane.pair(inner_c, inner_d)
        if fc < fd:
            # The minimum cannot lie right of d: d becomes the new right end, c the new d.
            b = d
            plane.move(right, b, baseline)
            d, fd = c, fc
            plane.move(inner_d, d, fd)
            c = b - INV_PHI * (b - a)
            fc = value(coefficients, c)
            plane.move(inner_c, c, fc)
            plane.probe(inner_c)
        else:
            # The minimum cannot lie left of c: c becomes the new left end, d the new c.
            a = c
            plane.move(left, a, baseline)
            c, fc = d, fd
            plane.move(inner_c, c, fc)
            d = a + INV_PHI * (b - a)
            fd = value(coefficients, d)
            plane.move(inner_d, d, fd)
            plane.probe(inner_d)
        evaluations += 1
        t.set("evaluations", evaluations)
        plane.path("bracket", [(a, baseline), (b, baseline)], state="frontier")
        chart.add("width", step, b - a)

    if b - a >= tolerance:
        t.note(f"Reached the steps limit, {max_steps}")
    middle = (a + b) / 2.0
    answer = plane.add(middle, value(coefficients, middle), label="minimum", shape="diamond")
    plane.mark(answer, "path")
    t.set("minimum at", middle)
    return middle


def run(input: dict, t: Tracer) -> None:
    coefficients = input["coefficients"]
    plane = t.plane("function", input["plane"])
    a, b = input["bracket"]
    # The curve itself, for the reader. The search sees only the values it asks for.
    samples = 48
    curve = []
    for k in range(samples + 1):
        x = a + (b - a) * k / samples
        curve.append((x, value(coefficients, x)))
    plane.path("f(x)", curve)
    chart = t.plot("bracket", ["width"], "step", "width of the bracket")
    golden_section_search(plane, chart, t, coefficients, a, b, input["tolerance"], input["max_steps"])
