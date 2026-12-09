"""Generators for the simple sorting variants: cocktail shaker, comb, gnome, odd-even, cycle, pancake, pigeonhole and stooge sort."""

from algoviz import Prng

from . import generator


def some_values(prng: Prng, size: int) -> list[int]:
    """Random values, few distinct values, or a sorted run with a few values out of place."""
    shape = prng.next_int(3)
    if shape == 0:
        return [prng.next_int(100) for _ in range(size)]
    if shape == 1:
        return [prng.next_int(4) for _ in range(size)]
    values = sorted(prng.next_int(100) for _ in range(size))
    for _ in range(prng.next_int(3)):  # a turtle, a rabbit or a swap: a few values far from home
        if size > 1:
            i = prng.next_int(size)
            j = prng.next_int(size)
            values[i], values[j] = values[j], values[i]
    return values


@generator(
    "sorting/cocktail-shaker-sort",
    "sorting/comb-sort",
    "sorting/gnome-sort",
    "sorting/odd-even-sort",
    "sorting/cycle-sort",
    "sorting/pancake-sort",
)
def values(prng: Prng) -> dict:
    return {"values": some_values(prng, prng.next_int(24))}


@generator("sorting/pigeonhole-sort")
def values_in_a_range(prng: Prng) -> dict:
    """Values from a range that may start below zero, narrow or wide."""
    low = prng.next_int(60) - 20
    width = 1 + prng.next_int(40)
    return {"values": [low + prng.next_int(width) for _ in range(prng.next_int(20))]}


@generator("sorting/stooge-sort")
def few_values(prng: Prng) -> dict:
    """At most eight values: stooge sort makes 121 calls for seven or eight, and 364 for ten."""
    return {"values": some_values(prng, prng.next_int(9))}
