"""Generators for tree, patience, strand, MSD radix and bogo sorts, smoothsort and dual-pivot quicksort."""

from algoviz import Prng

from . import generator


def shaped_values(prng: Prng, size: int, limit: int = 100) -> list[int]:
    """Values below limit: random, few distinct, or rising and falling stretches."""
    shape = prng.next_int(4)
    if shape == 0:
        return [prng.next_int(limit) for _ in range(size)]
    if shape == 1:
        return [prng.next_int(4) * (limit // 4) for _ in range(size)]
    values: list[int] = []
    while len(values) < size:
        length = min(1 + prng.next_int(8), size - len(values))
        stretch = sorted(prng.next_int(limit) for _ in range(length))
        if shape == 3 or prng.next_int(2) == 0:
            stretch.reverse()
        values.extend(stretch)
    return values


@generator(
    "sorting/tree-sort",
    "sorting/patience-sort",
    "sorting/smoothsort",
    "sorting/strand-sort",
    "sorting/dual-pivot-quicksort",
)
def values(prng: Prng) -> dict:
    return {"values": shaped_values(prng, prng.next_int(26))}


@generator("sorting/msd-radix-sort")
def decimal_keys(prng: Prng) -> dict:
    """Non-negative values with up to one to five decimal digits."""
    limit = 10 ** (1 + prng.next_int(5))
    return {"values": shaped_values(prng, prng.next_int(20), limit)}


@generator("sorting/bogosort")
def few_values(prng: Prng) -> dict:
    """At most five values, often repeated, with a cap on the shuffles that is sometimes reached."""
    size = prng.next_int(6)
    return {
        "values": [prng.next_int(1 + prng.next_int(10)) for _ in range(size)],
        "seed": prng.next_int(1 << 30),
        "max_shuffles": prng.next_int(60),
    }
