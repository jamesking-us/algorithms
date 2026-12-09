from algoviz import Prng

from . import generator


def number_table(n: int, cols: int) -> dict:
    """The numbers 1..n in reading order, as a grid `cols` wide. 1 is neither prime nor composite: left blank."""
    numbers: list[int | None] = [None] + list(range(2, n + 1))
    numbers += [None] * (-len(numbers) % cols)
    return {"values": [numbers[k : k + cols] for k in range(0, len(numbers), cols)]}


@generator("mathematics/sieve-of-eratosthenes")
def limit_and_table(prng: Prng) -> dict:
    n = 1 + prng.next_int(80)
    return {"n": n, "numbers": number_table(n, 1 + prng.next_int(10))}


@generator("mathematics/fisher-yates-shuffle")
def values_and_seed(prng: Prng) -> dict:
    values = [prng.next_int(100) for _ in range(prng.next_int(13))]
    return {"values": values, "seed": prng.next_int(1_000_000)}


@generator("mathematics/euclid-gcd")
def two_numbers(prng: Prng) -> dict:
    """Two numbers of any size up to 2^31 - 1; now and then consecutive Fibonacci numbers, or a zero."""
    choice = prng.next_int(8)
    if choice == 0:
        a, b = 1, 1
        for _ in range(prng.next_int(40)):
            a, b = a + b, a
        return {"a": a, "b": b}
    if choice == 1:
        return {"a": prng.next_int(50) * prng.next_int(2), "b": prng.next_int(50) * prng.next_int(2)}
    limit = [100, 100_000, 2**31 - 1][prng.next_int(3)]
    return {"a": prng.next_int(limit), "b": prng.next_int(limit)}


@generator("mathematics/fast-exponentiation")
def base_exponent_modulus(prng: Prng) -> dict:
    limit = [20, 2**31 - 1][prng.next_int(2)]
    return {"base": prng.next_int(limit), "exponent": prng.next_int(limit), "modulus": 1 + prng.next_int(limit)}


@generator("mathematics/extended-euclid")
def pair_or_inverse(prng: Prng) -> dict:
    """Two numbers below 10^9, or a number and a modulus of at least 2 to invert it by."""
    limit = [60, 5000, 10**9][prng.next_int(3)]
    if prng.next_int(3) == 0:
        return {"a": prng.next_int(limit), "modulus": 2 + prng.next_int(limit)}
    return {"a": prng.next_int(limit), "b": prng.next_int(limit)}


@generator("mathematics/newtons-method")
def polynomial_and_start(prng: Prng) -> dict:
    """A square root, or a cubic that only rises, so no estimate can run away; one time in six a flat tangent."""
    quarter = prng.next_int(81)  # starts are whole quarters, which binary holds exactly
    choice = prng.next_int(6)
    if choice == 0:
        coefficients, start = [-(1 + prng.next_int(99)), 0, 1], 0
    elif choice <= 2:
        coefficients, start = [-(1 + prng.next_int(99)), 0, 1], (1 + quarter) / 4
    else:
        coefficients, start = [prng.next_int(41) - 20, 1 + prng.next_int(9), 0, 1], (quarter - 40) / 4
    return {
        "coefficients": coefficients,
        "start": start,
        "tolerance": [1e-6, 1e-12][prng.next_int(2)],
        "max_steps": prng.next_int(13),
        "plane": {"x_min": -4 - prng.next_int(8), "x_max": 4 + prng.next_int(8), "y_min": -30, "y_max": 30},
    }


@generator("mathematics/monte-carlo-estimation")
def points_and_seed(prng: Prng) -> dict:
    return {
        "plane": {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1},
        "points": prng.next_int(41),
        "seed": prng.next_int(1_000_000),
    }


@generator("mathematics/reservoir-sampling")
def stream_and_k(prng: Prng) -> dict:
    """Sometimes the stream is shorter than k, so the reservoir never fills."""
    stream = [prng.next_int(100) for _ in range(prng.next_int(15))]
    return {"stream": stream, "k": 1 + prng.next_int(5), "seed": prng.next_int(1_000_000)}


@generator("mathematics/linear-congruential-generator")
def generator_parameters(prng: Prng) -> dict:
    """A small modulus, so that cycles turn up; the multiplier and increment may be far larger than it."""
    modulus = 1 + prng.next_int(40)
    limit = [modulus + 1, 2**31 - 1][prng.next_int(2)]
    return {
        "multiplier": prng.next_int(limit),
        "increment": prng.next_int(limit),
        "modulus": modulus,
        "seed": prng.next_int(modulus),
        "count": prng.next_int(31),
    }
