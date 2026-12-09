"""Activity selection: fit the most activities into one room by always taking the one that finishes first."""

from algoviz import Tracer

START, FINISH = 0, 1  # the columns of the table


def name(k: int) -> str:
    """Activities are named A, B, C, ... in input order."""
    return chr(ord("A") + k)


def select_activities(starts: list[int], finishes: list[int], t: Tracer) -> list[int]:
    """Return the indices of a largest set of activities of which no two overlap.

    Every activity finishes after it starts. One may start at the moment another finishes."""
    n = len(starts)
    order = sorted(range(n), key=lambda k: finishes[k])  # earliest finish first; ties stay in input order
    table = t.table("activities", [name(k) for k in order], ["from", "to"])
    for row in range(n):
        table.set(row, START, starts[order[row]])
        table.set(row, FINISH, finishes[order[row]])

    chosen: list[int] = []
    free_from = 0  # when the last chosen activity finishes
    for row in range(n):
        start = table.get(row, START)
        if not chosen or start >= free_from:
            chosen.append(order[row])
            free_from = table.get(row, FINISH)
            t.set("free from", free_from)
            table.mark(row, START, "path")
            table.mark(row, FINISH, "path")
        else:
            table.mark(row, START, "rejected")  # it starts before the room is free
            table.mark(row, FINISH, "rejected")
    t.set("chosen", len(chosen))
    return chosen


def run(input: dict, t: Tracer) -> None:
    select_activities(input["starts"], input["finishes"], t)
