"""Strassen multiplication: multiply two matrices with seven half-size products instead of eight."""

from algoviz import TracedNode, Tracer

Matrix = list[list[int]]

# The seven products, written with the quarters of the two matrices a call is given.
PRODUCTS = [
    "(A11 + A22) × (B11 + B22)",
    "(A21 + A22) × B11",
    "A11 × (B12 − B22)",
    "A22 × (B21 − B11)",
    "(A11 + A12) × B22",
    "(A21 − A11) × (B11 + B12)",
    "(A12 − A22) × (B21 + B22)",
]
# The quarters of the result, in reading order: C11, C12, C21, C22.
QUARTERS = ["M1 + M4 − M5 + M7", "M3 + M5", "M2 + M4", "M1 − M2 + M3 + M6"]


def add(x: Matrix, y: Matrix) -> Matrix:
    return [[p + q for p, q in zip(row_x, row_y)] for row_x, row_y in zip(x, y)]


def subtract(x: Matrix, y: Matrix) -> Matrix:
    return [[p - q for p, q in zip(row_x, row_y)] for row_x, row_y in zip(x, y)]


def quarter(x: Matrix, top: int, left: int) -> Matrix:
    """The quarter of x whose first cell is (top, left)."""
    half = len(x) // 2
    return [row[left : left + half] for row in x[top : top + half]]


def join(c11: Matrix, c12: Matrix, c21: Matrix, c22: Matrix) -> Matrix:
    """Put four quarters back together."""
    return [left + right for left, right in zip(c11, c12)] + [left + right for left, right in zip(c21, c22)]


class Strassen:
    """One multiplication, drawn as the tree of the calls it makes."""

    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.calls = t.nodes("calls", "tree")
        self.multiplications = 0  # how many products of two numbers have been needed
        self.explained = False  # whether the note about undrawn products has been given

    def multiply(self, a: Matrix, b: Matrix, node: TracedNode | None) -> Matrix:
        """Return a times b. Both are n by n, and n is a power of two.

        `node` is this call's node in the tree, or None if the call is not drawn.
        """
        n = len(a)
        if n == 1:
            self.multiplications += 1
            return [[a[0][0] * b[0][0]]]  # the base case: one multiplication of two numbers
        half = n // 2
        a11, a12, a21, a22 = quarter(a, 0, 0), quarter(a, 0, half), quarter(a, half, 0), quarter(a, half, half)
        b11, b12, b21, b22 = quarter(b, 0, 0), quarter(b, 0, half), quarter(b, half, 0), quarter(b, half, half)
        m1 = self.product(1, add(a11, a22), add(b11, b22), node)
        m2 = self.product(2, add(a21, a22), b11, node)
        m3 = self.product(3, a11, subtract(b12, b22), node)
        m4 = self.product(4, a22, subtract(b21, b11), node)
        m5 = self.product(5, add(a11, a12), b22, node)
        m6 = self.product(6, subtract(a21, a11), add(b11, b12), node)
        m7 = self.product(7, subtract(a12, a22), add(b21, b22), node)
        c11 = add(subtract(add(m1, m4), m5), m7)
        c12 = add(m3, m5)
        c21 = add(m2, m4)
        c22 = add(add(subtract(m1, m2), m3), m6)
        return join(c11, c12, c21, c22)

    def product(self, number: int, x: Matrix, y: Matrix, parent: TracedNode | None) -> Matrix:
        """Return x times y, which is product M`number` of the call drawn at `parent`.

        The first product of a drawn call is drawn in full. Each of the other six is a single
        node: it is computed in the same way, without drawing the calls below it.
        """
        if parent is None:
            return self.multiply(x, y, None)
        self.t.set(f"M{number}", PRODUCTS[number - 1])
        node = self.calls.create(len(x), f"M{number}")
        parent.set_child(str(number), node)
        return self.call(node, x, y, number == 1)

    def call(self, node: TracedNode, x: Matrix, y: Matrix, in_full: bool) -> Matrix:
        """Run the call drawn at `node` and return x times y. Its own seven products are drawn only if `in_full`."""
        n = len(x)
        if n == 1:
            self.t.enter("multiply", a=x[0][0], b=y[0][0])
        else:
            self.t.enter("multiply", n=n)
            if not in_full and not self.explained:
                self.explained = True
                self.t.note(
                    "From here on a product of two matrices is a single node. It makes seven products "
                    "of its own in the same way, and only the count of multiplications shows them"
                )
        node.mark("active")
        result = self.multiply(x, y, node if in_full else None)
        if n == 1:
            node.note(str(result[0][0]))
        node.mark("done")
        if n == 1 or not in_full:
            self.t.set("multiplications", self.multiplications)  # otherwise the calls below have shown it already
        self.t.exit()
        return result


def strassen(a: dict, b: dict, t: Tracer) -> Matrix:
    """Return the product of two n by n matrices of integers, where n is a power of two.

    `a` and `b` are tables in the standard input shape: `values` and the labels of the rows and columns.
    """
    n = len(a["values"])
    labels = [str(k + 1) for k in range(n)]
    t.grid("A", a)
    t.grid("B", b)
    c = t.table("C", labels, labels)
    t.set("schoolbook multiplications", n * n * n)

    work = Strassen(t)
    root = work.calls.create(n, "A×B")
    product = work.call(root, a["values"], b["values"], True)

    if n == 1:
        c.set(0, 0, product[0][0])
        return product
    half = n // 2
    for k, formula in enumerate(QUARTERS):
        top, left = half * (k // 2), half * (k % 2)
        t.set(f"C{k // 2 + 1}{k % 2 + 1}", formula)
        for r in range(top, top + half):
            for col in range(left, left + half):
                c.set(r, col, product[r][col])
    return product


def run(input: dict, t: Tracer) -> None:
    strassen(input["a"], input["b"], t)
