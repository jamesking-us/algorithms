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
