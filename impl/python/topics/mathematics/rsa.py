"""RSA, small enough to follow: make a key from two primes, then encrypt, decrypt and sign by raising numbers to powers modulo n."""

from algoviz import TracedGrid, Tracer

P, Q, N, PHI, E, D = range(6)  # the columns of the key
QUOTIENT, REMAINDER, MULTIPLE = range(3)  # the columns of the Euclid table


def gcd(a: int, b: int) -> int:
    while b != 0:
        a, b = b, a % b
    return a


def count_divisions(a: int, b: int) -> int:
    """How many divisions Euclid's algorithm makes for a and b, so that the table has a row for each."""
    count = 0
    while b != 0:
        a, b = b, a % b
        count += 1
    return count


def inverse(e: int, phi: int, t: Tracer) -> int:
    """Return the d below phi with e·d leaving 1 when divided by phi, by the extended Euclidean algorithm.

    e and phi must share no factor. Only the multiple of e is kept: every row has r ≡ e·y, modulo phi."""
    rows = count_divisions(phi, e) + 2
    table = t.table("euclid", [str(i) for i in range(rows)], ["q", "r", "y"])
    old_r, old_y = phi, 0  # phi ≡ e·0
    table.set(0, REMAINDER, old_r)
    table.set(0, MULTIPLE, old_y)
    r, y = e, 1  # e ≡ e·1
    table.set(1, REMAINDER, r)
    table.set(1, MULTIPLE, y)
    i = 1  # the row that holds r and y
    while r != 0:
        q = old_r // r
        # The row before, minus q times this row: the congruence stays true.
        old_r, r = r, old_r - q * r
        old_y, y = y, old_y - q * y
        i += 1
        table.set(i, QUOTIENT, q)
        table.set(i, REMAINDER, r)
        table.set(i, MULTIPLE, y)
    # The last remainder before 0 is the common divisor, 1, so 1 ≡ e·old_y.
    table.mark(i - 1, REMAINDER, "path")
    table.mark(i - 1, MULTIPLE, "path")
    d = old_y
    if d < 0:
        d += phi  # the same number modulo phi, brought into the range 0 to phi - 1
    t.note(f"{e} × {d} leaves 1 when divided by {phi}: d = {d}")
    return d


def make_key(p: int, q: int, e: int, t: Tracer) -> tuple[TracedGrid, int, int, int]:
    """Return the key table, n, e and d. The public key is n and e; the private key is n and d.

    p and q must be different odd primes with a product below 2^31. If e shares a factor with
    (p - 1)(q - 1), the next odd numbers are tried."""
    key = t.table("key", ["key"], ["p", "q", "n", "φ", "e", "d"])
    key.set(0, P, p)
    key.set(0, Q, q)
    n = p * q
    key.set(0, N, n)
    phi = (p - 1) * (q - 1)  # how many numbers below n share no factor with n
    key.set(0, PHI, phi)
    t.note(f"For every m below n and every k, m to the power k·{phi} + 1 leaves m when divided by n")
    common = gcd(e, phi)
    while common != 1:
        t.note(f"{e} and {phi} share the factor {common}, so {e} has no inverse modulo {phi}: try {e + 2}")
        e += 2
        common = gcd(e, phi)
    key.set(0, E, e)
    d = inverse(e, phi, t)
    key.set(0, D, d)
    # e·d = k·phi + 1, so raising to e and then to d gives back what was there.
    for column in (N, E):
        key.mark(0, column, "done")
    key.mark(0, D, "path")
    t.note(f"Publish n = {n} and e = {e}; keep d secret. Without p and q, finding d means factoring n")
    return key, n, e, d


def binary_digits(n: int) -> list[int]:
    """The bits of n as they are written in binary: the most significant first."""
    digits = [n % 2]
    n //= 2
    while n > 0:
        digits.append(n % 2)
        n //= 2
    digits.reverse()
    return digits


def power_mod(base: int, exponent: int, modulus: int, name: str, t: Tracer) -> int:
    """Return base to the power exponent, modulo modulus, squaring once for each bit of the exponent.

    The modulus must be below 2^31, so that every product is below 2^62."""
    digits = binary_digits(exponent)
    places = [str(k) for k in range(len(digits) - 1, -1, -1)]  # the bit under k is worth 2^k
    bits = t.grid("bits of " + name, {"values": [digits], "row_labels": [name], "col_labels": places})
    result = 1 % modulus
    square = base % modulus  # the base to the power 1, then 2, 4, 8, ...
    t.set("result", result)
    t.set("square", square)
    for i in range(len(digits) - 1, -1, -1):  # from the least significant bit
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


def run(input: dict, t: Tracer) -> None:
    key, n, e, d = make_key(input["p"], input["q"], input["e"], t)
    if "message" in input:
        message = input["message"]
        t.set("message", message)
        t.note(f"Encrypt {message}: raise it to the power e = {e}, modulo n. Anyone with the public key can")
        key.get(0, E)
        cipher = power_mod(message, e, n, "e", t)
        t.set("ciphertext", cipher)
        t.note(f"Decrypt {cipher}: raise it to the power d = {d}, modulo n. Only the holder of d can")
        key.get(0, D)
        plain = power_mod(cipher, d, n, "d", t)
        t.set("decrypted", plain)
        t.note(f"{message} to the power e·d is {plain} again, modulo n: the message is back")
    else:
        digest = input["digest"]
        t.set("digest", digest)
        t.note(f"Sign {digest}: raise it to the power d = {d}, modulo n. Only the holder of d can")
        key.get(0, D)
        signature = power_mod(digest, d, n, "d", t)
        t.set("signature", signature)
        t.note(f"Check {signature}: raise it to the power e = {e}, modulo n. Anyone with the public key can")
        key.get(0, E)
        check = power_mod(signature, e, n, "e", t)
        t.set("checked", check)
        if check == digest:
            t.note(f"The check gives {digest} back: the signature was made with d")
        else:
            t.note(f"The check gives {check}, not {digest}: the signature is not valid")
