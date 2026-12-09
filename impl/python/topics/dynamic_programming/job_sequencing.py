"""Job sequencing with deadlines: earn the most by doing the best jobs, each in the latest free slot it allows."""

from algoviz import Tracer

DEADLINE, PROFIT, SLOT = 0, 1, 2  # the columns of the jobs table


def name(k: int) -> str:
    """Jobs are named A, B, C, ... in input order."""
    return chr(ord("A") + k)


def sequence(deadlines: list[int], profits: list[int], t: Tracer) -> list[int]:
    """Each job takes one unit of time and earns its profit if it is done by its deadline.
    Return the job done in each time slot 1, 2, ... (by input index), or -1 for an idle slot.

    There is at least one job, every deadline is at least 1, and every profit is positive."""
    n = len(deadlines)
    order = sorted(range(n), key=lambda k: -profits[k])  # most profitable first; ties stay in input order
    jobs = t.table("jobs", [name(k) for k in order], ["deadline", "profit", "slot"])
    for row in range(n):
        jobs.set(row, DEADLINE, deadlines[order[row]])
        jobs.set(row, PROFIT, profits[order[row]])
    last = max(deadlines)
    slots = t.table("slots", ["profit"], [str(s) for s in range(1, last + 1)])  # an empty slot reads 0

    done_in = [-1] * last
    total = 0
    for row in range(n):
        deadline = jobs.get(row, DEADLINE)
        profit = jobs.get(row, PROFIT)
        # The latest free slot by the deadline, which leaves the earlier slots for jobs due sooner.
        slot = deadline
        while slot >= 1 and slots.get(0, slot - 1) != 0:
            slot -= 1
        if slot >= 1:
            slots.set(0, slot - 1, profit)
            jobs.set(row, SLOT, slot)
            jobs.mark(row, PROFIT, "path")
            done_in[slot - 1] = order[row]
            total += profit
            t.set("profit", total)
        else:
            jobs.mark(row, PROFIT, "rejected")  # every slot up to its deadline is taken
    return done_in


def run(input: dict, t: Tracer) -> None:
    sequence(input["deadlines"], input["profits"], t)
