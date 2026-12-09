"""Egg dropping: the fewest drops that always find the highest floor an egg survives, with a few eggs to break."""

from algoviz import Tracer


def span(low: int, high: int) -> str:
    """Words for the floors from low to high that are still to be tested."""
    if low > high:
        return "nothing is left to test"
    if low == high:
        return f"floor {low} is left to test"
    return f"floors {low} to {high} are left to test"


def egg_drop(eggs: int, floors: int, t: Tracer) -> int:
    """Return the fewest drops that are always enough, however the eggs land, with this many eggs and floors."""
    row_labels = ["1 egg"] + [f"{e} eggs" for e in range(2, eggs + 1)]
    drops = t.table("drops", row_labels, [str(f) for f in range(floors + 1)])
    # drops[e - 1][f]: the fewest drops that are always enough with e eggs and f floors to test
    first = [[0] * (floors + 1) for _ in range(eggs)]  # the floor that strategy drops from first
    for e in range(1, eggs + 1):
        drops.set(e - 1, 0, 0)  # no floors to test: no drops
    for f in range(1, floors + 1):
        drops.set(0, f, f)  # one egg: try every floor from the bottom up
        first[0][f] = 1

    for e in range(2, eggs + 1):
        for f in range(1, floors + 1):
            best = -1
            for x in range(1, f + 1):  # drop from floor x of the f
                breaks = drops.get(e - 2, x - 1)  # it breaks: the x - 1 floors below remain, with one egg fewer
                survives = drops.get(e - 1, f - x)  # it survives: the f - x floors above remain
                worst = 1 + max(breaks, survives)
                if best == -1 or worst < best:
                    best = worst
                    first[e - 1][f] = x
            drops.set(e - 1, f, best)
    fewest = drops.value(eggs - 1, floors)
    t.set("fewest drops", fewest)

    # Follow the strategy down its worst case: each drop goes the way that leaves more drops to make.
    eggs_left, floors_left, safe = eggs, floors, 0  # floors safe + 1 to safe + floors_left are still in question
    while floors_left > 0:
        x = first[eggs_left - 1][floors_left]
        drops.mark(eggs_left - 1, floors_left, "path")
        floor = safe + x
        if eggs_left > 1 and drops.value(eggs_left - 2, x - 1) > drops.value(eggs_left - 1, floors_left - x):
            below = span(safe + 1, floor - 1)
            t.note(f"Drop from floor {floor}. Worst case: it breaks, and {below} with one egg fewer")
            eggs_left -= 1
            floors_left = x - 1
        else:
            t.note(f"Drop from floor {floor}. Worst case: it survives, and {span(floor + 1, safe + floors_left)}")
            safe = floor
            floors_left -= x
    drops.mark(eggs_left - 1, floors_left, "path")
    return fewest


def run(input: dict, t: Tracer) -> None:
    egg_drop(input["eggs"], input["floors"], t)
