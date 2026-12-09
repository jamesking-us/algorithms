"""Matrix-chain multiplication: the order of multiplying a chain of matrices that costs least."""

from algoviz import TracedGrid, Tracer


def matrix_chain(dims: list[int], t: Tracer) -> tuple[int, str]:
    """Matrix k (counting from 0) has dims[k] rows and dims[k + 1] columns.

    Return the fewest scalar multiplications that multiply the whole chain, and an order
    that achieves it, written with brackets.
    """
    n = len(dims) - 1
    names = [chr(ord("A") + k) for k in range(n)]  # the matrices are called A, B, C, ...
    row_labels = [f"{names[k]} {dims[k]}x{dims[k + 1]}" for k in range(n)]
    dp = t.table("dp", row_labels, names)  # dp[i][j]: the cheapest way to multiply matrices i..j
    split = [[0] * n for _ in range(n)]  # where that cheapest way makes its last multiplication
    for i in range(n):
        dp.set(i, i, 0)  # a single matrix needs no multiplication

    for length in range(2, n + 1):
        t.set("chain length", length)
        for i in range(n - length + 1):
            j = i + length - 1
            best = -1
            for k in range(i, j):
                left = dp.get(i, k)
                right = dp.get(k + 1, j)
                cost = left + right + dims[i] * dims[k + 1] * dims[j + 1]
                if best == -1 or cost < best:
                    best = cost
                    split[i][j] = k
            dp.set(i, j, best)
    cheapest = dp.value(0, n - 1)
    t.set("cost", cheapest)
    order = parenthesize(dp, split, names, 0, n - 1)
    t.set("order", order)
    return cheapest, order


def parenthesize(dp: TracedGrid, split: list[list[int]], names: list[str], i: int, j: int) -> str:
    """Mark the subchains that the best order multiplies, and write that order with brackets."""
    if i == j:
        return names[i]
    dp.mark(i, j, "path")
    k = split[i][j]
    left = parenthesize(dp, split, names, i, k)
    right = parenthesize(dp, split, names, k + 1, j)
    return "(" + left + " " + right + ")"


def run(input: dict, t: Tracer) -> None:
    matrix_chain(input["dims"], t)
