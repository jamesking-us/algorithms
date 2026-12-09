from algoviz import Prng

from . import generator


@generator(
    "sorting/bubble-sort",
    "sorting/heapsort",
    "sorting/insertion-sort",
    "sorting/merge-sort",
    "sorting/quicksort",
    "sorting/selection-sort",
    "sorting/shellsort",
    "sorting/three-way-quicksort",
)
def values(prng: Prng) -> dict:
    return {"values": [prng.next_int(100) for _ in range(prng.next_int(24))]}


@generator("sorting/counting-sort")
def small_keys(prng: Prng) -> dict:
    """Values that are safe to use as array indices: 0..k for a small k."""
    k = prng.next_int(20)
    return {"values": [prng.next_int(k + 1) for _ in range(prng.next_int(24))]}


@generator("sorting/radix-sort")
def decimal_keys(prng: Prng) -> dict:
    """Non-negative values with one to four decimal digits."""
    limit = 10 ** (1 + prng.next_int(4))
    return {"values": [prng.next_int(limit) for _ in range(prng.next_int(24))]}


@generator("sorting/bucket-sort")
def values_for_buckets(prng: Prng) -> dict:
    """Values below a limit, spread out or bunched together, and one to eight buckets."""
    limit = [10, 100, 1000][prng.next_int(3)]
    spread = limit if prng.next_int(3) > 0 else 1 + prng.next_int(limit)  # a narrow spread crowds a few buckets
    values = [prng.next_int(spread) for _ in range(prng.next_int(20))]
    return {"values": values, "buckets": 1 + prng.next_int(8), "limit": limit}
