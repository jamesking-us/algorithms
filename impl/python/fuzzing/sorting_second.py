"""Generators for the hybrid, external and network sorts, and for selection by median of medians."""

from algoviz import Prng

from . import generator


def shaped_values(prng: Prng, size: int) -> list[int]:
    """Values with some structure: random, rising and falling stretches, or many repeats."""
    shape = prng.next_int(4)
    if shape == 0:
        return [prng.next_int(100) for _ in range(size)]
    if shape == 1:
        return [prng.next_int(4) for _ in range(size)]
    values: list[int] = []
    while len(values) < size:  # stretches that rise or fall, sometimes with equal neighbours
        length = min(1 + prng.next_int(8), size - len(values))
        stretch = sorted(prng.next_int(60 if shape == 2 else 12) for _ in range(length))
        if prng.next_int(2) == 0:
            stretch.reverse()
        values.extend(stretch)
    return values


@generator("sorting/timsort")
def values_and_min_run(prng: Prng) -> dict:
    return {"values": shaped_values(prng, prng.next_int(28)), "min_run": 1 + prng.next_int(6)}


@generator("sorting/introsort")
def values_for_introsort(prng: Prng) -> dict:
    """Now and then a long input that is mostly one value, which drives the depth to its limit."""
    if prng.next_int(4) == 0:
        values = [50] * (20 + prng.next_int(12))
        for _ in range(prng.next_int(4)):
            values[prng.next_int(len(values))] = prng.next_int(100)
        return {"values": values}
    return {"values": shaped_values(prng, prng.next_int(32))}


@generator("sorting/external-merge-sort")
def values_memory_and_fan_in(prng: Prng) -> dict:
    """Memory for 3 to 7 values and any fan-in it allows: from a single run to four merge passes."""
    memory = 3 + prng.next_int(5)
    fan_in = 2 + prng.next_int(memory - 2)
    return {"values": shaped_values(prng, prng.next_int(30)), "memory": memory, "fan_in": fan_in}


@generator("sorting/bitonic-sort")
def power_of_two_values(prng: Prng) -> dict:
    """1, 2, 4, 8, 16 or 32 values: the network is defined for powers of two."""
    return {"values": shaped_values(prng, 1 << prng.next_int(6))}


@generator("searching/median-of-medians")
def values_and_rank(prng: Prng) -> dict:
    """Up to 64 values, so that some inputs have more than five groups and the median of medians needs a pivot too."""
    values = shaped_values(prng, 1 + prng.next_int(64))
    return {"values": values, "k": prng.next_int(len(values))}
