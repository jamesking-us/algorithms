from algoviz import Prng

from . import generator


@generator("recursion/combinations")
def values_and_k(prng: Prng) -> dict:
    """0 to 6 values from -9 to 9 (repeats allowed) and a k from 0 to the number of values."""
    n = prng.next_int(7)
    values = [prng.next_int(19) - 9 for _ in range(n)]
    return {"values": values, "k": prng.next_int(n + 1)}


@generator("recursion/gray-code")
def bit_count(prng: Prng) -> dict:
    """1 to 5 bits."""
    return {"bits": 1 + prng.next_int(5)}


@generator("recursion/maximum-subarray-divide-and-conquer", "recursion/counting-inversions")
def small_integers(prng: Prng) -> dict:
    """1 to 16 values. Narrow ranges give many ties; one time in four every value is negative."""
    n = 1 + prng.next_int(16)
    spread = [3, 10, 50][prng.next_int(3)]
    values = [prng.next_int(2 * spread + 1) - spread for _ in range(n)]
    if prng.next_int(4) == 0:
        values = [-1 - abs(v) for v in values]
    return {"values": values}


@generator("recursion/integer-partitions")
def small_number(prng: Prng) -> dict:
    """n from 0 to 9."""
    return {"n": prng.next_int(10)}


@generator("recursion/knights-tour")
def board_and_start(prng: Prng) -> dict:
    """A board on which the search ends quickly: 1, 2, 3, 5, 6 or 8 squares wide.

    On a 5-by-5 board the knight starts on a square of the corner colour, the only squares a tour can
    start from; from the others the search would try every path before giving up. 4-by-4 and 7-by-7
    boards are left out for the same reason: some of their squares need many thousands of backtracks.
    """
    n = [1, 2, 3, 5, 6, 8][prng.next_int(6)]
    r = prng.next_int(n)
    c = prng.next_int(n)
    if n == 5 and (r + c) % 2 == 1:
        c = c - 1 if c > 0 else 1
    return {"n": n, "start": [r, c]}


@generator("recursion/dancing-links")
def exact_cover_instance(prng: Prng) -> dict:
    """A table of 1 to 7 options (rows) over 2 to 6 items (columns), each option a non-empty set of items.

    Half the time the options include a random partition of the items, so that at least one exact
    cover exists.
    """
    items = 2 + prng.next_int(5)
    options: list[list[int]] = []
    if prng.next_int(2) == 0:
        order = list(range(items))
        prng.shuffle(order)
        k = 0
        while k < items:
            size = 1 + prng.next_int(3)
            options.append(sorted(order[k : k + size]))
            k += size
    while len(options) < 7 and (not options or prng.next_int(3) != 0):
        option = [item for item in range(items) if prng.next_int(3) == 0]
        if option:
            options.append(option)
    prng.shuffle(options)
    options = options[:7]
    values = [[1 if item in option else None for item in range(items)] for option in options]
    return {"options": {"values": values, "row_labels": [chr(ord("A") + r) for r in range(len(options))],
                        "col_labels": [chr(ord("a") + i) for i in range(items)]}}


@generator("recursion/recursive-fractals")
def shape_and_depth(prng: Prng) -> dict:
    """One of the four shapes at a depth of 0 to 3, on a plane of random size."""
    shape = ["koch", "snowflake", "sierpinski", "h-tree"][prng.next_int(4)]
    width = 10 * (1 + prng.next_int(20))
    height = 10 * (1 + prng.next_int(20))
    return {"shape": shape, "depth": prng.next_int(4), "plane": {"x_min": 0, "x_max": width, "y_min": 0, "y_max": height}}


@generator("recursion/skyline-problem")
def buildings(prng: Prng) -> dict:
    """0 to 9 buildings with walls on 0..20 and heights 1 to 9; on the narrow grid many walls and heights coincide."""
    top = [6, 20][prng.next_int(2)]
    result = []
    for _ in range(prng.next_int(10)):
        left = prng.next_int(top)
        right = left + 1 + prng.next_int(top - left)
        result.append([left, right, 1 + prng.next_int(9)])
    return {"plane": {"x_min": 0, "x_max": top + 1, "y_min": 0, "y_max": 10}, "buildings": result}
