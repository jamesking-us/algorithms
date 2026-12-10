"""Baby-step giant-step: solve a^x ≡ b (mod p) in about √p steps instead of p.

Write the unknown exponent as x = i·m + j with m about √p and 0 ≤ i, j < m. Then a^x = b becomes
a^j = b · a^(−m·i). Store the m baby steps a^0, a^1, ..., a^(m−1) in a hash table, then take giant
steps b, b·a^(−m), b·a^(−2m), ... and look each one up. The first match gives x.
"""

from algoviz import TracedBuckets, TracedGrid, Tracer

BABY, GIANT = 0, 1  # the rows of the steps table


def power_mod(base: int, exponent: int, modulus: int) -> int:
    """base to the power exponent, modulo modulus, by repeated squaring. The modulus is below 2^31."""
    result = 1 % modulus
    base %= modulus
    while exponent > 0:
        if exponent % 2 == 1:
            result = result * base % modulus
        base = base * base % modulus
        exponent //= 2
    return result


def find(table: TracedBuckets, key: int) -> int:
    """The exponent stored with key in the table, or −1 if key is not there."""
    bucket = key % table.count()
    table.probe(bucket)
    for i in range(table.size(bucket)):
        if table.key(bucket, i) == key:
            return table.value(bucket, i)
    return -1


def discrete_log(a: int, b: int, p: int, table: TracedBuckets, steps: TracedGrid, t: Tracer) -> int | None:
    """Return the smallest x ≥ 0 with a^x ≡ b (mod p), or None if there is none.

    p is a prime below 2^31, a and b are from 1 to p − 1, and the steps table has a column for each of
    the m = ⌈√p⌉ steps."""
    m = steps.cols()
    t.set("m", m)
    # Baby steps: a^j for j = 0 .. m − 1, each stored with its exponent j.
    value = 1
    for j in range(m):
        steps.set(BABY, j, value)
        if find(table, value) >= 0:
            steps.mark(BABY, j, "rejected")  # a repeat: the smaller exponent is already stored
        else:
            table.put(value % table.count(), value, j)
        value = value * a % p
    # Giant steps: b · a^(−m·i) for i = 0 .. m − 1. Multiplying by a^(−m) jumps the exponent back by m.
    factor = power_mod(power_mod(a, p - 2, p), m, p)  # a^(−m): by Fermat, a^(p−2) is the inverse of a
    t.set("a^(-m)", factor)
    gamma = b % p
    for i in range(m):
        steps.set(GIANT, i, gamma)
        j = find(table, gamma)
        if j >= 0:
            steps.mark(BABY, j, "path")
            steps.mark(GIANT, i, "path")
            x = i * m + j
            t.set("x", x)
            t.note(f"{a}^{j} ≡ {b} · {a}^(-{m}·{i}) (mod {p}), so {a}^({i}·{m} + {j}) ≡ {b}: x = {x}")
            return x
        steps.mark(GIANT, i, "visited")
        gamma = gamma * factor % p
    t.note(f"No giant step meets a baby step: no power of {a} is {b} modulo {p}")
    return None


def steps_for(p: int) -> int:
    """m = ⌈√p⌉, the smallest m with m·m ≥ p, so that i·m + j covers every exponent below p."""
    m = 1
    while m * m < p:
        m += 1
    return m


def run(input: dict, t: Tracer) -> None:
    t.legend("rejected", "Repeat")
    a, b, p = input["a"], input["b"], input["p"]
    t.set("a", a)
    t.set("b", b)
    t.set("p", p)
    m = steps_for(p)
    table = t.buckets("baby steps", input["buckets"])
    steps = t.table("steps", ["a^j", "b·a^(-m·i)"], [str(k) for k in range(m)])
    discrete_log(a, b, p, table, steps, t)
