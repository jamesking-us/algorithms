from algoviz import Prng

from . import generator


def random_string(prng: Prng, alphabet: str, max_length: int) -> str:
    return "".join(alphabet[prng.next_int(len(alphabet))] for _ in range(prng.next_int(max_length + 1)))


@generator("dynamic-programming/longest-common-subsequence")
def two_strings(prng: Prng) -> dict:
    alphabet = "ACGT" if prng.next_int(2) == 0 else "ABCDEFGH"
    return {"a": random_string(prng, alphabet, 9), "b": random_string(prng, alphabet, 9)}


def random_values(prng: Prng, count: int, low: int, high: int) -> list[int]:
    """`count` integers, each from low to high inclusive."""
    return [low + prng.next_int(high - low + 1) for _ in range(count)]


@generator("dynamic-programming/fibonacci")
def small_n(prng: Prng) -> dict:
    return {"n": prng.next_int(11)}


@generator("dynamic-programming/coin-change")
def coins_and_amount(prng: Prng) -> dict:
    denominations = list(range(1, 10))
    prng.shuffle(denominations)
    return {"coins": denominations[: 1 + prng.next_int(4)], "amount": prng.next_int(13)}


@generator("dynamic-programming/knapsack-01")
def items_and_capacity(prng: Prng) -> dict:
    count = prng.next_int(6)
    return {
        "weights": random_values(prng, count, 1, 6),
        "values": random_values(prng, count, 1, 9),
        "capacity": prng.next_int(10),
    }


@generator("dynamic-programming/edit-distance")
def two_similar_strings(prng: Prng) -> dict:
    alphabet = "AB" if prng.next_int(2) == 0 else "ABCDEF"
    return {"a": random_string(prng, alphabet, 8), "b": random_string(prng, alphabet, 8)}


@generator("dynamic-programming/longest-increasing-subsequence")
def values_with_repeats(prng: Prng) -> dict:
    return {"values": random_values(prng, prng.next_int(13), 0, 15)}


@generator("dynamic-programming/kadane")
def gains_and_losses(prng: Prng) -> dict:
    return {"values": random_values(prng, 1 + prng.next_int(14), -9, 9)}


@generator("dynamic-programming/rod-cutting")
def prices(prng: Prng) -> dict:
    return {"prices": random_values(prng, prng.next_int(10), 1, 20)}


@generator("dynamic-programming/subset-sum")
def numbers_and_target(prng: Prng) -> dict:
    return {"values": random_values(prng, prng.next_int(7), 1, 9), "target": prng.next_int(13)}


@generator("dynamic-programming/matrix-chain-multiplication")
def chain_dimensions(prng: Prng) -> dict:
    return {"dims": random_values(prng, 2 + prng.next_int(6), 1, 9)}


@generator("dynamic-programming/activity-selection")
def activities(prng: Prng) -> dict:
    """Up to ten activities on a short day, so that many overlap and many share a finish time."""
    starts = random_values(prng, prng.next_int(11), 0, 15)
    return {"starts": starts, "finishes": [start + 1 + prng.next_int(7) for start in starts]}


@generator("dynamic-programming/fractional-knapsack")
def items_to_cut(prng: Prng) -> dict:
    """Small weights and values, so that equal ratios and exact fits are common."""
    count = prng.next_int(8)
    return {
        "weights": random_values(prng, count, 1, 12),
        "values": random_values(prng, count, 0, 30),
        "capacity": prng.next_int(41),
    }
