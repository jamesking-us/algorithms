from algoviz import Prng

from . import generator

SPREAD = 60  # values are drawn from 0 .. SPREAD-1, so short arrays have gaps and long ones repeats


def random_values(prng: Prng, min_size: int = 0, max_size: int = 24) -> list[int]:
    size = min_size + prng.next_int(max_size - min_size + 1)
    return [prng.next_int(SPREAD) for _ in range(size)]


def random_target(prng: Prng, values: list[int]) -> int:
    """Half the time a value that is present; otherwise anything, including out of range."""
    if values and prng.next_int(2) == 0:
        return values[prng.next_int(len(values))]
    return prng.next_int(SPREAD + 10) - 5


@generator("searching/linear-search")
def values_and_target(prng: Prng) -> dict:
    values = random_values(prng)
    return {"values": values, "target": random_target(prng, values)}


@generator(
    "searching/binary-search",
    "searching/lower-and-upper-bound",
    "searching/interpolation-search",
    "searching/exponential-search",
)
def sorted_values_and_target(prng: Prng) -> dict:
    values = sorted(random_values(prng))
    return {"values": values, "target": random_target(prng, values)}


@generator("searching/two-pointers")
def sorted_values_and_pair_sum(prng: Prng) -> dict:
    values = sorted(random_values(prng))
    if len(values) >= 2 and prng.next_int(2) == 0:
        i = prng.next_int(len(values) - 1)
        j = i + 1 + prng.next_int(len(values) - 1 - i)
        target = values[i] + values[j]
    else:
        target = prng.next_int(2 * SPREAD)
    return {"values": values, "target": target}


@generator("searching/sliding-window")
def values_and_window_size(prng: Prng) -> dict:
    values = [value - 15 for value in random_values(prng, min_size=1)]
    return {"values": values, "k": 1 + prng.next_int(len(values))}


@generator("searching/quickselect")
def values_and_rank(prng: Prng) -> dict:
    values = random_values(prng, min_size=1)
    return {"values": values, "k": prng.next_int(len(values))}


@generator("searching/ternary-search")
def unimodal_values(prng: Prng) -> dict:
    """Distinct values that strictly rise to a peak and then strictly fall."""
    pool = list(range(100))
    prng.shuffle(pool)
    distinct = sorted(pool[: 1 + prng.next_int(24)])
    peak = distinct.pop()
    shape = prng.next_int(4)  # 0: only rising, 1: only falling, otherwise a peak inside
    rising, falling = [], []
    for value in distinct:
        if shape == 0 or (shape >= 2 and prng.next_int(2) == 0):
            rising.append(value)
        else:
            falling.append(value)
    return {"values": rising + [peak] + falling[::-1]}
