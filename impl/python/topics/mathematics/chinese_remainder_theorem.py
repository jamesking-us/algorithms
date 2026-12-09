"""Chinese remainder theorem: find x from its remainders, combining the congruences x ≡ a (mod m) two at a time."""

from algoviz import Tracer

A, M, CHECK = range(3)  # the columns of the congruence table
X, MODULUS, GCD, INVERSE, K = range(5)  # the columns of the table of combined congruences


def extended_gcd(a: int, b: int) -> tuple[int, int, int]:
    """Return (g, x, y) with g the greatest common divisor of a and b, and a·x + b·y = g (its own topic: Extended Euclid)."""
    old_r, r = a, b
    old_x, x = 1, 0
    old_y, y = 0, 1
    while r != 0:
        q = old_r // r
        old_r, r = r, old_r - q * r
        old_x, x = x, old_x - q * x
        old_y, y = y, old_y - q * y
    return old_r, old_x, old_y


def floor_mod(a: int, m: int) -> int:
    """The remainder of a divided by m, from 0 to m - 1 even when a is negative."""
    return (a % m + m) % m


def chinese_remainder(congruences: list[list[int]], t: Tracer) -> tuple[int, int] | None:
    """Return (x, M): every number ≡ x (mod M) satisfies all the congruences x ≡ a (mod m), or None if none does.

    Each pair is [a, m] with 0 <= a < m. The least common multiple of the moduli must be below 2^31."""
    count = len(congruences)
    table = t.table("congruences", [str(i + 1) for i in range(count)], ["a", "m", "x mod m"])
    for i, (a, m) in enumerate(congruences):
        table.set(i, A, a)
        table.set(i, M, m)
    steps = t.table("combined", ["1"] + [f"1 to {i + 1}" for i in range(1, count)], ["x", "M", "g", "inverse", "k"])
    x = table.get(0, A)  # the first congruence on its own: x ≡ a (mod m)
    modulus = table.get(0, M)
    steps.set(0, X, x)
    steps.set(0, MODULUS, modulus)
    for i in range(1, count):
        a = table.get(i, A)
        m = table.get(i, M)
        # Every solution so far is x + modulus·k. Find the k with x + modulus·k ≡ a (mod m), i.e. modulus·k ≡ a − x.
        g, u, _ = extended_gcd(modulus, m)  # modulus·u + m·v = g
        steps.set(i, GCD, g)
        difference = a - x
        if difference % g != 0:
            # modulus·k − (a − x) is a multiple of m, so g, which divides both modulus and m, must divide a − x.
            steps.mark(i, GCD, "rejected")
            t.note(f"{g} divides both moduli but not {a} − {x} = {difference}: no number satisfies them all")
            return None
        step = m // g  # k only matters modulo m / g
        inverse = floor_mod(u, step)  # (modulus / g)·u ≡ 1 (mod m / g)
        steps.set(i, INVERSE, inverse)
        k = floor_mod(difference // g, step) * inverse % step
        steps.set(i, K, k)
        x = x + modulus * k
        modulus = modulus // g * m  # the least common multiple of the moduli so far
        steps.set(i, X, x)
        steps.set(i, MODULUS, modulus)
        t.note(f"x = {x} works for congruences 1 to {i + 1}, and so does every number that differs from it by a multiple of {modulus}")
    steps.mark(count - 1, X, "path")
    steps.mark(count - 1, MODULUS, "path")
    for i in range(count):  # check: divide x by each modulus
        m = table.get(i, M)
        table.set(i, CHECK, x % m)
        table.mark(i, CHECK, "done")
    return x, modulus


def run(input: dict, t: Tracer) -> None:
    chinese_remainder(input["congruences"], t)
