"""Generators for the d-ary, leftist, skew and pairing heaps and the 2-3, AA and scapegoat trees."""

from algoviz import Prng

from . import generator


def ordered(prng: Prng, keys: list[int]) -> list[int]:
    """The keys as drawn, or rising, or falling: the orders that unbalance a plain search tree."""
    direction = prng.next_int(3)
    if direction == 1:
        keys.sort()
    elif direction == 2:
        keys.sort(reverse=True)
    return keys


@generator("trees/d-ary-heap")
def d_ary_heap_operations(prng: Prng) -> dict:
    """d from 2 to 5, a capacity that is sometimes reached, a start that is heapified, then inserts and extractions."""
    d = 2 + prng.next_int(4)
    capacity = 1 + prng.next_int(16)
    values = ordered(prng, [prng.next_int(100) for _ in range(prng.next_int(capacity + 1))])
    operations: list[list] = []
    for _ in range(prng.next_int(14)):
        if prng.next_int(2) == 0:
            operations.append(["insert", prng.next_int(100)])
        else:
            operations.append(["extract_min"])
    return {"d": d, "capacity": capacity, "values": values, "operations": operations}


def mergeable_heap_operations(prng: Prng) -> dict:
    """One or two heaps of up to 9 keys, with repeats, then inserts and extractions with at most one union."""
    input: dict = {"first": ordered(prng, [prng.next_int(60) for _ in range(prng.next_int(10))])}
    if prng.next_int(2) == 0:
        input["second"] = ordered(prng, [prng.next_int(60) for _ in range(prng.next_int(10))])
    union_at = prng.next_int(5) if "second" in input else -1
    operations: list[list] = []
    for k in range(prng.next_int(8)):
        if k == union_at:
            operations.append(["union"])
        elif prng.next_int(2) == 0:
            operations.append(["insert", prng.next_int(60)])
        else:
            operations.append(["extract_min"])
    input["operations"] = operations
    return input


@generator("trees/leftist-heap")
def leftist_heap_operations(prng: Prng) -> dict:
    return mergeable_heap_operations(prng)


@generator("trees/skew-heap")
def skew_heap_operations(prng: Prng) -> dict:
    return mergeable_heap_operations(prng)


@generator("trees/pairing-heap")
def pairing_heap_operations(prng: Prng) -> dict:
    """Inserts of distinct keys, extractions, and decreases of a present key to a smaller one not in use."""
    unused = list(range(1, 100))
    prng.shuffle(unused)
    present: list[int] = []
    operations: list[list] = []
    for _ in range(prng.next_int(28)):
        choice = prng.next_int(6)
        if choice <= 2 or not present:
            key = unused.pop()
            present.append(key)
            operations.append(["insert", key])
        elif choice == 3:
            present.remove(min(present))
            operations.append(["extract_min"])
        else:
            key = present[prng.next_int(len(present))]
            smaller = [k for k in unused if k < key]
            if smaller:
                new = smaller[prng.next_int(len(smaller))]
                unused.remove(new)
                present.remove(key)
                present.append(new)
                operations.append(["decrease", key, new])
    if prng.next_int(4) == 0:
        operations.append(["extract_min"])  # sometimes on an empty heap
    return {"operations": operations}


def search_tree_operations(prng: Prng, inserts: int) -> dict:
    """Inserts in random, rising or falling order with repeats, then searches that hit and miss."""
    keys = ordered(prng, [prng.next_int(50) for _ in range(prng.next_int(inserts + 1))])
    operations: list[list] = [["insert", key] for key in keys]
    for _ in range(prng.next_int(5)):
        operations.append([["contains", "insert"][prng.next_int(2)], prng.next_int(50)])
    return {"operations": operations}


@generator("trees/two-three-tree")
def two_three_tree_operations(prng: Prng) -> dict:
    return search_tree_operations(prng, 22)


@generator("trees/aa-tree")
def aa_tree_operations(prng: Prng) -> dict:
    return search_tree_operations(prng, 18)


@generator("trees/scapegoat-tree")
def scapegoat_tree_operations(prng: Prng) -> dict:
    return search_tree_operations(prng, 22)
