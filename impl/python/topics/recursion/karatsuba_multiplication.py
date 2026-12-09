"""Karatsuba multiplication: multiply two long numbers with three half-length products instead of four."""

from algoviz import TracedNode, Tracer


def digits(x: int) -> int:
    """How many decimal digits x has. Zero has one."""
    count = 1
    while x >= 10:
        x //= 10
        count += 1
    return count


def split_text(x: int, half: int) -> str:
    """x with a bar before its last `half` digits: 1234 with half 2 is 12|34."""
    low = str(x % 10**half)
    return str(x // 10**half) + "|" + "0" * (half - len(low)) + low


class Karatsuba:
    """One multiplication, drawn as the tree of the calls it makes."""

    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.calls = t.nodes("calls", "tree")
        self.multiplications = 0  # how many products of two single digits have been needed

    def multiply(self, x: int, y: int, parent: TracedNode | None = None, part: str = "") -> int:
        """Return x times y. Neither may be negative, and both must be below 10^8.

        The call hangs its node under `parent`, as child number `part`."""
        if x == 0 or y == 0:
            return 0  # nothing to multiply, so nothing is drawn
        self.t.enter("multiply", x=x, y=y)
        size = max(digits(x), digits(y))
        if size == 1:
            node = self.calls.create(1, f"{x}×{y}")
            if parent is not None:
                parent.set_child(part, node)
            product = x * y  # the base case: one multiplication of two digits
            self.multiplications += 1
            node.note(str(product))
            node.mark("done")
            self.t.set("multiplications", self.multiplications)
            self.t.exit()
            return product

        node = self.calls.create(size)
        if parent is not None:
            parent.set_child(part, node)
        half = size // 2
        scale = 10**half
        a, b = x // scale, x % scale  # x = a·scale + b
        c, d = y // scale, y % scale  # y = c·scale + d
        node.note(split_text(x, half) + " × " + split_text(y, half))
        node.mark("active")
        high = self.multiply(a, c, node, "1")
        low = self.multiply(b, d, node, "2")
        # (a - b)(c - d) = ac - ad - bc + bd, so one more product gives the middle: ad + bc = ac + bd - (a - b)(c - d).
        cross = self.multiply(abs(a - b), abs(c - d), node, "3")
        if (a < b) != (c < d):
            cross = -cross  # the two differences have opposite signs
        middle = high + low - cross
        product = high * scale * scale + middle * scale + low
        sign = "−" if cross >= 0 else "+"
        self.t.note(f"{x} × {y} = {high} × {scale * scale} + ({high} + {low} {sign} {abs(cross)}) × {scale} + {low}")
        node.note(str(product))
        node.mark("done")
        self.t.exit()
        return product


def run(input: dict, t: Tracer) -> None:
    x, y = input["x"], input["y"]
    t.set("schoolbook multiplications", digits(x) * digits(y))
    product = Karatsuba(t).multiply(x, y)
    t.set("product", str(product))
