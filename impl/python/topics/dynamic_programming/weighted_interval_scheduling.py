"""Weighted interval scheduling: the most valuable set of jobs of which no two overlap."""

from algoviz import TracedPlane, Tracer

FROM, TO, VALUE, BEFORE, BEST = 0, 1, 2, 3, 4  # the columns of the table


def name(k: int) -> str:
    """Jobs are named A, B, C, ... in input order."""
    return chr(ord("A") + k)


def draw(timeline: TracedPlane, order: list[int], row: int, n: int, start: int, finish: int, state: str | None) -> None:
    """Draw the job in table row `row` as a bar from its start to its finish, row 1 at the top."""
    y = float(n + 1 - row)
    timeline.path(name(order[row - 1]), [(float(start), y), (float(finish), y)], state=state)


def schedule(starts: list[int], finishes: list[int], values: list[int], t: Tracer) -> list[int]:
    """Return the indices of a set of jobs of greatest total value of which no two overlap.

    There is at least one job, and every job finishes after it starts. One may start at the
    moment another finishes."""
    n = len(starts)
    order = sorted(range(n), key=lambda k: finishes[k])  # earliest finish first; ties stay in input order
    jobs = t.table("jobs", ["none"] + [name(k) for k in order], ["from", "to", "value", "p", "best"])
    timeline = t.plane("timeline", {"x_min": 0, "x_max": max(finishes), "y_min": 0, "y_max": n + 1, "x_label": "time"})
    for row in range(1, n + 1):
        k = order[row - 1]
        jobs.set(row, FROM, starts[k])
        jobs.set(row, TO, finishes[k])
        jobs.set(row, VALUE, values[k])
        timeline.add(float(starts[k]), float(n + 1 - row), name(k))
        draw(timeline, order, row, n, starts[k], finishes[k], None)
    jobs.set(0, BEST, 0)  # no jobs at all are worth nothing

    for j in range(1, n + 1):
        start = jobs.get(j, FROM)
        draw(timeline, order, j, n, start, jobs.value(j, TO), "active")
        timeline.path("start", [(float(start), 0.0), (float(start), float(n + 1))], state="pivot")
        # p(j): the last row whose job is over by the time job j starts. The "to" column is sorted.
        p = 0
        lo, hi = 1, j - 1
        while lo <= hi:
            mid = (lo + hi) // 2
            if jobs.get(mid, TO) <= start:
                p = mid
                lo = mid + 1
            else:
                hi = mid - 1
        jobs.set(j, BEFORE, p)
        value = jobs.get(j, VALUE)
        with_j = jobs.get(p, BEST)  # job j, then the best of rows 1..p
        without_j = jobs.get(j - 1, BEST)  # the best of rows 1..j-1
        jobs.set(j, BEST, max(value + with_j, without_j))
        draw(timeline, order, j, n, start, jobs.value(j, TO), None)
    timeline.path("start", [])
    t.set("best", jobs.value(n, BEST))

    # Walk back from the last row. Take job j if it is worth taking, then jump to p(j).
    chosen: list[int] = []
    j = n
    while j > 0:
        p = jobs.value(j, BEFORE)
        if jobs.value(j, VALUE) + jobs.value(p, BEST) >= jobs.value(j - 1, BEST):
            chosen.append(order[j - 1])
            jobs.mark(j, BEST, "path")
            draw(timeline, order, j, n, jobs.value(j, FROM), jobs.value(j, TO), "path")
            for k in range(j - 1, p, -1):  # rows p+1..j-1 all overlap job j
                jobs.mark(k, BEST, "rejected")
                draw(timeline, order, k, n, jobs.value(k, FROM), jobs.value(k, TO), "rejected")
            j = p
        else:
            jobs.mark(j, BEST, "rejected")
            draw(timeline, order, j, n, jobs.value(j, FROM), jobs.value(j, TO), "rejected")
            j -= 1
    chosen.reverse()
    return chosen


def run(input: dict, t: Tracer) -> None:
    schedule(input["starts"], input["finishes"], input["values"], t)
