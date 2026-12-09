"""Fast exponentiation: raise a number to a large power, modulo m, by squaring instead of multiplying one at a time."""

from algoviz import Tracer


def binary_digits(n: int) -> list[int]:
    """The bits of n as they are written in binary: the most significant first."""
    digits = [n % 2]
    n //= 2
    while n > 0:
        digits.append(n % 2)
        n //= 2
    digits.reverse()
    return digits


def power_mod(base: int, exponent: int, modulus: int, t: Tracer) -> int:
    """Return base to the power exponent, modulo modulus. The modulus must be below 2^31."""
    bits = t.array("bits", binary_digits(exponent))
    result = 1 % modulus
    square = base % modulus  # the base to the power 1, then 2, 4, 8, ...: squared once for each bit
    multiplications = 0
    t.set("result", result)
    t.set("square", square)
    for i in range(bits.size() - 1, -1, -1):  # from the least significant bit
        bits.range("bits left", 0, i)
        if bits.get(i) == 1:
            result = result * square % modulus  # this power of two is part of the exponent
            multiplications += 1
            bits.mark(i, "path")
            t.set("result", result)
        if i > 0:  # after the last bit, another square would never be used
            square = square * square % modulus
            multiplications += 1
            t.set("square", square)
    bits.range("bits left", 0, -1)
    t.set("multiplications", multiplications)
    t.note(f"Multiplying by the base one step at a time would take {max(exponent - 1, 0)} multiplications")
    return result


def run(input: dict, t: Tracer) -> None:
    power_mod(input["base"], input["exponent"], input["modulus"], t)
