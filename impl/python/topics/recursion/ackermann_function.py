"""Ackermann function: a total, computable function that grows faster than any primitive recursive one."""

from algoviz import TracedGrid, TracedPlot, Tracer


class Ackermann:
    """Evaluates A(m, n) by the definition, counting calls and plotting how deep the stack is."""

    def __init__(self, values: TracedGrid, depth: TracedPlot, t: Tracer) -> None:
        self.values = values  # values[m][n] = A(m, n), written each time a call returns it
        self.depth = depth
        self.t = t
        self.calls = 0

    def a(self, m: int, n: int, level: int) -> int:
        self.t.enter("A", m=m, n=n)
        self.calls += 1
        self.t.set("calls", self.calls)
        self.depth.add("stack depth", self.calls, level)
        if m == 0:
            result = n + 1
        elif n == 0:
            result = self.a(m - 1, 1, level + 1)
        else:
            inner = self.a(m, n - 1, level + 1)  # the inner call must finish before the outer can start
            result = self.a(m - 1, inner, level + 1)
        self.values.set(m, n, result)
        self.t.exit()
        return result


def widest_n(m: int, n: int, widest: list[int]) -> int:
    """A(m, n), untraced, keeping in widest[0] the largest second argument of any call. It sizes the table."""
    widest[0] = max(widest[0], n)
    if m == 0:
        return n + 1
    if n == 0:
        return widest_n(m - 1, 1, widest)
    return widest_n(m - 1, widest_n(m, n - 1, widest), widest)


def run(input: dict, t: Tracer) -> None:
    m, n = input["m"], input["n"]
    widest = [0]
    widest_n(m, n, widest)
    values = t.table("values", [f"m={r}" for r in range(m + 1)], [str(c) for c in range(widest[0] + 1)])
    depth = t.plot("depth", ["stack depth"], "call", "depth")
    ackermann = Ackermann(values, depth, t)
    result = ackermann.a(m, n, 1)
    values.mark(m, n, "done")
    t.set("A", result)
