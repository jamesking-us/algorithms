"""Diffie-Hellman key exchange, small enough to follow: two people agree on a secret number while everything they send is overheard."""

from algoviz import TracedGrid, Tracer

P, G, A, B = range(4)  # the columns of the public table: what an eavesdropper sees
SECRET, SENDS, RECEIVES, SHARED = range(4)  # the columns of the parties table
ALICE, BOB = range(2)  # its rows


def binary_digits(n: int) -> list[int]:
    """The bits of n as they are written in binary: the most significant first."""
    digits = [n % 2]
    n //= 2
    while n > 0:
        digits.append(n % 2)
        n //= 2
    digits.reverse()
    return digits


def bits_of(exponent: int, name: str, t: Tracer) -> TracedGrid:
    """A table of the bits of an exponent, the most significant on the left."""
    digits = binary_digits(exponent)
    places = [str(k) for k in range(len(digits) - 1, -1, -1)]  # the bit under k is worth 2^k
    return t.grid("bits of " + name, {"values": [digits], "row_labels": [name], "col_labels": places})


def power_mod(base: int, bits: TracedGrid, modulus: int, t: Tracer) -> int:
    """Return base to the power whose bits are in the table, modulo modulus, squaring once for each bit.

    The modulus must be below 2^31, so that every product is below 2^62."""
    count = bits.cols()
    for i in range(count):
        if bits.value(0, i) == 1:
            bits.mark(0, i, "idle")  # clear the marks left by an earlier use of the same exponent
    result = 1 % modulus
    square = base % modulus  # the base to the power 1, then 2, 4, 8, ...
    t.set("result", result)
    t.set("square", square)
    for i in range(count - 1, -1, -1):  # from the least significant bit
        if bits.get(0, i) == 1:
            result = result * square % modulus  # this power of two is part of the exponent
            bits.mark(0, i, "path")
            t.set("result", result)
        if i > 0:  # after the last bit, another square would never be used
            square = square * square % modulus
            t.set("square", square)
    t.set("square", None)
    t.set("result", None)
    return result


def exchange(p: int, g: int, a: int, b: int, t: Tracer) -> tuple[TracedGrid, int]:
    """Run the exchange; return the table of what was sent in the open, and the shared secret.

    p is a prime below 2^31, g a number from 2 to p - 1, and a and b the secret exponents, from 1 to p - 2."""
    public = t.table("public", ["sent"], ["p", "g", "A", "B"])
    public.set(0, P, p)
    public.set(0, G, g)
    parties = t.table("parties", ["Alice", "Bob"], ["secret", "sends", "receives", "shared"])
    parties.set(ALICE, SECRET, a)
    parties.set(BOB, SECRET, b)
    bits_a = bits_of(a, "a", t)
    bits_b = bits_of(b, "b", t)

    t.note("Alice sends A = g^a mod p. Working back from A to a is the discrete logarithm problem")
    a_public = power_mod(g, bits_a, p, t)
    parties.set(ALICE, SENDS, a_public)
    public.set(0, A, a_public)
    t.note("Bob sends B = g^b mod p")
    b_public = power_mod(g, bits_b, p, t)
    parties.set(BOB, SENDS, b_public)
    public.set(0, B, b_public)

    parties.set(ALICE, RECEIVES, b_public)
    parties.set(BOB, RECEIVES, a_public)
    t.note("Alice raises B to her secret a: (g^b)^a = g^(a·b)")
    alice_secret = power_mod(b_public, bits_a, p, t)
    parties.set(ALICE, SHARED, alice_secret)
    t.note("Bob raises A to his secret b: (g^a)^b = g^(a·b), the same number")
    bob_secret = power_mod(a_public, bits_b, p, t)
    parties.set(BOB, SHARED, bob_secret)
    parties.mark(ALICE, SHARED, "path")
    parties.mark(BOB, SHARED, "path")
    return public, alice_secret


def eavesdrop(public: TracedGrid, t: Tracer) -> int:
    """Find the shared secret from the public numbers alone, by trying every exponent x until g^x = A. Only for a small p."""
    p = public.get(0, P)
    g = public.get(0, G)
    a_public = public.get(0, A)
    t.note(f"An eavesdropper has p, g, A and B. Try g^x for x = 1, 2, 3, ... until it equals A = {a_public}")
    tries = t.table("g^x", ["g^x"], [str(x) for x in range(1, p)])
    value = 1
    x = 0
    while True:  # A is a power of g, and g^(p - 1) = 1, so this stops by x = p - 1
        x += 1
        value = value * g % p
        tries.set(0, x - 1, value)
        if value == a_public:
            break
    tries.mark(0, x - 1, "target")
    t.note(f"g^{x} = A, so {x} does the work of Alice's secret: raise B to it")
    b_public = public.get(0, B)
    secret = power_mod(b_public, bits_of(x, "x", t), p, t)
    t.set("overheard secret", secret)
    return secret


def run(input: dict, t: Tracer) -> None:
    public, _ = exchange(input["p"], input["g"], input["a"], input["b"], t)
    if input.get("eavesdrop", False):
        eavesdrop(public, t)
