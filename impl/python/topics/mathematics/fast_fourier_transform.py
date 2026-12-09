"""Fast Fourier transform: multiply two polynomials by turning each into its values at the n-th roots of 1,
multiplying value by value, and turning the products back into coefficients."""

import math

from algoviz import TracedArray, TracedGraph, Tracer, fmath


class Values:
    """Complex numbers, kept as real and imaginary parts and drawn as points of the complex plane."""

    def __init__(self, name: str, extent: int, t: Tracer) -> None:
        self.name = name
        self.re: list[float] = []
        self.im: list[float] = []
        spec = {"x_min": -extent, "x_max": extent, "y_min": -extent, "y_max": extent,
                "x_label": "real", "y_label": "imaginary"}
        self.plane = t.plane(name, spec)

    def add(self, x: float, y: float) -> None:
        self.re.append(x)
        self.im.append(y)
        self.plane.add(x, y, self.name + str(len(self.re) - 1))

    def size(self) -> int:
        return len(self.re)

    def set(self, k: int, x: float, y: float) -> None:
        self.re[k] = x
        self.im[k] = y
        self.plane.move(k, x, y)

    def swap(self, i: int, j: int) -> None:
        x = self.re[i]
        y = self.im[i]
        self.set(i, self.re[j], self.im[j])
        self.set(j, x, y)


def size_bound(coefficients: list[int]) -> int:
    """No value of the polynomial on the unit circle is larger than the sum of its coefficients' sizes."""
    return sum(abs(c) for c in coefficients)


def extent(bound: int) -> int:
    """Half the width of a plane that holds values up to the bound, with a margin."""
    return bound + bound // 4 + 1


def coefficients(name: str, given: list[int], n: int, t: Tracer) -> Values:
    """A polynomial's coefficients, lowest power first, padded with zeros to n."""
    values = Values(name, extent(size_bound(given)), t)
    for k in range(n):
        values.add(float(given[k]) if k < len(given) else 0.0, 0.0)
    return values


def reorder(values: Values) -> None:
    """Move every element to the index whose binary digits are those of its own index, reversed."""
    n = values.size()
    j = 0  # i with its bits reversed: counts upwards from the high bit instead of the low one
    for i in range(1, n):
        bit = n // 2
        while j >= bit:  # this bit of j is 1: clear it and carry into the next lower bit
            j -= bit
            bit //= 2
        j += bit
        if i < j:
            values.swap(i, j)


def network_drawing(n: int) -> dict:
    """The butterfly network: a column of n nodes before the first stage and after each one, and its wires."""
    stages = 0
    while (1 << stages) < n:
        stages += 1
    nodes = []
    for stage in range(stages + 1):
        for row in range(n):
            x = 0.5 if stages == 0 else 0.08 + 0.84 * stage / stages
            y = 0.5 if n == 1 else 0.1 + 0.8 * row / (n - 1)
            nodes.append({"label": str(row), "x": x, "y": y})
    edges = []
    half = 1
    for stage in range(stages):
        for row in range(n):
            partner = row ^ half  # the other end of its butterfly
            edges.append([stage * n + row, (stage + 1) * n + row])
            edges.append([stage * n + partner, (stage + 1) * n + row])
        half *= 2
    return {"directed": True, "nodes": nodes, "edges": edges}


def transform(values: Values, invert: bool, t: Tracer, network: TracedGraph | None = None) -> None:
    """Replace a polynomial's n coefficients by its values at the n-th roots of 1, in place. n must be a power of two.

    Entry k ends up holding the value at w^k, where w = cos(2π/n) + i·sin(2π/n). With invert, w turns the
    other way and every butterfly halves its results: that turns values back into coefficients."""
    n = values.size()
    reorder(values)
    size = 2
    stage = 0
    while size <= n:
        half = size // 2
        for k in range(half):
            # The k-th power of the size-th root of 1: k/size of a full turn round the unit circle.
            angle = 2.0 * fmath.PI * k / size
            if invert:
                angle = -angle
            wr = fmath.cos(angle)
            wi = fmath.sin(angle)
            t.set("w", f"e^({'-' if invert else ''}2πi·{k}/{size})")
            for start in range(0, n, size):
                i = start + k
                j = i + half
                values.plane.pair(i, j)
                # i holds the value of the even-indexed half, j that of the odd-indexed half.
                ur = values.re[i]
                ui = values.im[i]
                vr = values.re[j] * wr - values.im[j] * wi  # w times the value at j
                vi = values.re[j] * wi + values.im[j] * wr
                if invert:
                    values.set(i, (ur + vr) * 0.5, (ui + vi) * 0.5)
                    values.set(j, (ur - vr) * 0.5, (ui - vi) * 0.5)
                else:
                    values.set(i, ur + vr, ui + vi)
                    values.set(j, ur - vr, ui - vi)
                if network is not None:
                    for row in (i, j):
                        network.mark_edge(stage * n + i, (stage + 1) * n + row, "tree")
                        network.mark_edge(stage * n + j, (stage + 1) * n + row, "tree")
        size *= 2
        stage += 1
    t.set("w", None)


def multiply(first: list[int], second: list[int], t: Tracer) -> TracedArray:
    """Return the coefficients of the product of two polynomials, each given lowest power first."""
    length = len(first) + len(second) - 1
    n = 1
    while n < length:
        n *= 2
    a = coefficients("a", first, n, t)
    b = coefficients("b", second, n, t)
    t.note(f"The product has {length} coefficients, so both are padded with zeros to {n}, a power of two")

    t.note("Transform a: reorder by reversed binary index, then combine pairs, stage by stage")
    transform(a, False, t)
    t.note("Transform b in the same way")
    transform(b, False, t)

    t.note("Multiply value by value: these are the values of the product at the same points")
    c = Values("c", extent(size_bound(first) * size_bound(second)), t)  # no value of the product is larger
    for k in range(n):
        c.add(a.re[k] * b.re[k] - a.im[k] * b.im[k], a.re[k] * b.im[k] + a.im[k] * b.re[k])

    t.note("Transform c back: w turns the other way, and every butterfly halves, which divides by n in the end")
    transform(c, True, t)
    t.note("Every value now lies on the real axis, up to rounding error: round each to a whole number")
    product = t.array("product", [0] * length)
    for k in range(length):
        product.set(k, math.floor(c.re[k] + 0.5))
    return product


def digits(x: int) -> list[int]:
    """The decimal digits of x, the units first."""
    result = [x % 10]
    x //= 10
    while x > 0:
        result.append(x % 10)
        x //= 10
    return result


def multiply_numbers(x: int, y: int, t: Tracer) -> int:
    """Return x times y, multiplying their digits as the coefficients of two polynomials in 10."""
    # One more digit, a zero, so that the last carry has a place to go.
    product = multiply(digits(x) + [0], digits(y), t)
    t.note("Each coefficient is a sum of digit products. Carry the tens upwards to get the digits")
    carry = 0
    for i in range(product.size()):
        total = product.get(i) + carry
        product.set(i, total % 10)
        carry = total // 10
        t.set("carry", carry)
    result = 0
    for i in range(product.size() - 1, -1, -1):
        result = result * 10 + product.peek(i)
    t.set("product", result)
    return result


def run(input: dict, t: Tracer) -> None:
    if "x" in input:
        multiply_numbers(input["x"], input["y"], t)
    elif "values" in input:
        given = input["values"]
        n = len(given)
        values = coefficients("a", given, n, t)
        network = t.graph("network", network_drawing(n))
        t.note("Each column of the network is the array after one more stage; each pair of crossing wires is a butterfly")
        transform(values, False, t, network)
        t.note(f"Entry k now holds the value of the polynomial at the k-th of the {n} roots of 1")
    else:
        multiply(input["a"], input["b"], t)
