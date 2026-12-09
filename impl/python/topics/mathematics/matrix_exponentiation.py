"""Matrix exponentiation: the nth Fibonacci number from the nth power of a 2 × 2 matrix, found by repeated squaring."""

from algoviz import TracedGrid, Tracer


def binary_digits(n: int) -> list[int]:
    """The bits of n as they are written in binary: the most significant first."""
    digits = [n % 2]
    n //= 2
    while n > 0:
        digits.append(n % 2)
        n //= 2
    digits.reverse()
    return digits


def multiply(a: TracedGrid, b: TracedGrid, product: TracedGrid, modulus: int) -> None:
    """Write a × b into product, which may be a or b itself: every entry is worked out before any is written.

    With a modulus of 0 nothing is reduced, and the entries must stay below 2^31."""
    entries = [[0, 0], [0, 0]]
    for i in range(2):
        for j in range(2):
            total = 0
            for k in range(2):  # row i of a times column j of b
                left = a.get(i, k)
                right = b.get(k, j)
                total += left * right
            entries[i][j] = total % modulus if modulus > 0 else total
    for i in range(2):
        for j in range(2):
            product.set(i, j, entries[i][j])


def fibonacci(n: int, modulus: int, t: Tracer) -> int:
    """Return the nth Fibonacci number, modulo modulus unless it is 0. Without a modulus n must be at most 45.

    [[1, 1], [1, 0]] to the power n is [[F(n + 1), F(n)], [F(n), F(n - 1)]]: each multiplication by the matrix
    moves the pair (F(k + 1), F(k)) one step along."""
    labels = ["0", "1"]
    result = t.table("result", labels, labels)
    for i in range(2):
        for j in range(2):
            result.set(i, j, 1 if i == j else 0)  # the identity: the matrix to the power 0
    power = t.table("power", labels, labels)
    for i in range(2):
        for j in range(2):
            power.set(i, j, 0 if i == 1 and j == 1 else 1)  # the matrix to the power 1, then 2, 4, 8, ...
    digits = binary_digits(n)
    places = [str(k) for k in range(len(digits) - 1, -1, -1)]  # the bit under k is worth 2^k
    bits = t.grid("bits of n", {"values": [digits], "row_labels": ["n"], "col_labels": places})
    for i in range(len(digits) - 1, -1, -1):  # from the least significant bit
        if bits.get(0, i) == 1:
            multiply(result, power, result, modulus)  # this power of two is part of n
            bits.mark(0, i, "path")
        if i > 0:  # after the last bit, another square would never be used
            multiply(power, power, power, modulus)
            t.set("power of the matrix", 2 ** (len(digits) - i))
    answer = result.get(0, 1)
    result.mark(0, 1, "path")
    t.set("F(n)", answer)
    if modulus > 0:
        t.note(f"F({n}) leaves {answer} when divided by {modulus}")
    else:
        t.note(f"F({n}) = {answer}")
    return answer


def run(input: dict, t: Tracer) -> None:
    fibonacci(input["n"], input.get("modulus", 0), t)
