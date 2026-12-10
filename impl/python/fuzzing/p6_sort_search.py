"""Generators for binary insertion sort, bead sort, library sort, flashsort, Batcher's odd-even mergesort,
rotated-array search, peak finding, the k-th of two sorted arrays and fractional cascading."""

from algoviz import Prng

from . import generator


def shaped_values(prng: Prng, size: int, limit: int = 100) -> list[int]:
    """Values below limit: random, few distinct, rising or falling."""
    shape = prng.next_int(4)
    if shape == 0:
        return [prng.next_int(limit) for _ in range(size)]
    if shape == 1:
        return [prng.next_int(4) * (limit // 4) for _ in range(size)]
    values = sorted(prng.next_int(limit) for _ in range(size))
    if shape == 3:
        values.reverse()
    return values


def distinct_sorted(prng: Prng, size: int, limit: int = 100) -> list[int]:
    """`size` distinct rising values below limit (size <= limit)."""
    pool = list(range(limit))
    prng.shuffle(pool)
    return sorted(pool[:size])


@generator("sorting/binary-insertion-sort", "sorting/library-sort")
def values(prng: Prng) -> dict:
    return {"values": shaped_values(prng, prng.next_int(25))}


@generator("sorting/bead-sort")
def small_counts(prng: Prng) -> dict:
    """One to ten values from 0 to at most 12, at least one of them positive."""
    size = 1 + prng.next_int(10)
    top = 1 + prng.next_int(12)
    values = shaped_values(prng, size, top + 1)
    if max(values) == 0:
        values[prng.next_int(size)] = top
    return {"values": values}


@generator("sorting/flashsort")
def values_and_classes(prng: Prng) -> dict:
    """Up to 24 values, spread out or bunched, sometimes with one outlier, and 1 to n classes."""
    size = prng.next_int(25)
    limit = [10, 100, 1000][prng.next_int(3)]
    values = shaped_values(prng, size, limit)
    if size > 0 and prng.next_int(4) == 0:
        values[prng.next_int(size)] = 10 * limit  # an outlier crowds everything else into class 0
    return {"values": values, "classes": 1 + prng.next_int(max(1, size))}


@generator("sorting/batcher-odd-even-mergesort")
def power_of_two_values(prng: Prng) -> dict:
    size = 1 << prng.next_int(6)  # 1 to 32
    if prng.next_int(4) == 0:
        return {"values": [prng.next_int(2) for _ in range(size)]}
    return {"values": shaped_values(prng, size)}


@generator("searching/rotated-array-search")
def rotated_values_and_target(prng: Prng) -> dict:
    size = prng.next_int(25)
    values = distinct_sorted(prng, size)
    turn = prng.next_int(size) if size > 0 else 0
    values = values[turn:] + values[:turn]
    if size > 0 and prng.next_int(3) > 0:
        target = values[prng.next_int(size)]
    else:
        target = prng.next_int(100)
    return {"values": values, "target": target}


@generator("searching/peak-finding")
def row_or_grid(prng: Prng) -> dict:
    """A row of 1 to 32 values, or a grid of 1 to 7 rows by 1 to 9 columns, often with plateaus."""
    limit = 5 + prng.next_int(95)
    if prng.next_int(2) == 0:
        return {"values": [prng.next_int(limit) for _ in range(1 + prng.next_int(32))]}
    rows, cols = 1 + prng.next_int(7), 1 + prng.next_int(9)
    return {"heights": {"values": [[prng.next_int(limit) for _ in range(cols)] for _ in range(rows)]}}


@generator("searching/kth-of-two-sorted-arrays")
def two_sorted_and_k(prng: Prng) -> dict:
    """Two sorted arrays of up to 16 values each, not both empty, with repeats, and k between 1 and their total."""
    limit = 5 + prng.next_int(95)
    a = sorted(prng.next_int(limit) for _ in range(prng.next_int(17)))
    b = sorted(prng.next_int(limit) for _ in range(prng.next_int(17)))
    if not a and not b:
        b = [prng.next_int(limit)]
    return {"a": a, "b": b, "k": 1 + prng.next_int(len(a) + len(b))}


@generator("searching/fractional-cascading")
def lists_and_queries(prng: Prng) -> dict:
    """One to five sorted lists of one to eight values, with repeats, and one to three queries."""
    limit = 10 + prng.next_int(90)
    lists = [sorted(prng.next_int(limit) for _ in range(1 + prng.next_int(8))) for _ in range(1 + prng.next_int(5))]
    queries = [prng.next_int(limit + 10) - 5 for _ in range(1 + prng.next_int(3))]
    return {"lists": lists, "queries": queries}
