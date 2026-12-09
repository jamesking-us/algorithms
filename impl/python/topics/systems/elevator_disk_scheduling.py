"""Disk scheduling: the head of a disk serves a queue of cylinder requests. FCFS takes them in the
order they came, SSTF always the nearest, SCAN sweeps to the end of the disk and back like an
elevator, and C-SCAN sweeps one way only, jumping back to the start for the next sweep."""

from algoviz import TracedArray, TracedPlot, Tracer

POLICIES = ["FCFS", "SSTF", "SCAN", "C-SCAN"]
UP, DOWN, EITHER = 1, -1, 0


def nearest(queue: TracedArray, served: list[bool], head: int, direction: int) -> int:
    """The waiting request closest to the head, looking only up, only down or either way.
    Ties go to the request that came first. -1 if there is none."""
    best = -1
    best_distance = 0
    for i in range(queue.size()):
        if served[i]:
            continue
        cylinder = queue.get(i)
        if direction == UP and cylinder < head or direction == DOWN and cylinder > head:
            continue
        distance = abs(cylinder - head)
        if best < 0 or distance < best_distance:
            best = i
            best_distance = distance
    return best


def serve(policy: str, queue: TracedArray, cylinders: int, start: int, direction: int, chart: TracedPlot, t: Tracer) -> int:
    """Serve every request under one policy, plotting the head's cylinder against the distance it
    has travelled. Return the total seek distance."""
    n = queue.size()
    served = [False] * n
    head = start
    moved = 0
    chart.add(policy, moved, head)
    left = n
    fcfs_next = 0
    while left > 0:
        if policy == "FCFS":
            k = fcfs_next
            queue.get(k)
            fcfs_next += 1
        elif policy == "SSTF":
            k = nearest(queue, served, head, EITHER)
        else:
            k = nearest(queue, served, head, direction)
        if k < 0:
            # Nothing is left ahead: run on to the edge of the disk.
            edge = cylinders - 1 if direction == UP else 0
            moved += abs(edge - head)
            head = edge
            chart.add(policy, moved, head)
            if policy == "SCAN":
                t.note(f"SCAN: no request left ahead, so the head runs on to cylinder {edge} and turns round")
                direction = -direction
            else:
                other = 0 if direction == UP else cylinders - 1
                t.note(f"C-SCAN: the head runs on to cylinder {edge} and returns to cylinder {other} without serving")
                moved += abs(other - head)
                head = other
                chart.add(policy, moved, head)
            continue
        cylinder = queue.peek(k)
        moved += abs(cylinder - head)
        head = cylinder
        served[k] = True
        left -= 1
        queue.mark(k, "done")
        chart.add(policy, moved, head)
    t.set(f"{policy} seek", moved)
    return moved


def compare(requests: list[int], cylinders: int, start: int, direction: int, t: Tracer) -> list[int]:
    """Run the four policies on the same queue. Return each one's total seek distance."""
    queue = t.array("requests", requests)
    chart = t.plot("head", POLICIES, "distance travelled", "cylinder")
    explanations = [
        "First come, first served: the requests in the order they came",
        "Shortest seek time first: always the nearest request, in either direction",
        "SCAN: keep moving one way, serving what is passed, to the end of the disk; then turn",
        "C-SCAN: serve in one direction only; from the end, return to the other end without serving",
    ]
    seeks = []
    for p in range(len(POLICIES)):
        if p > 0:
            for i in range(queue.size()):
                queue.mark(i, "idle")  # every request waits again
        t.note(explanations[p])
        seeks.append(serve(POLICIES[p], queue, cylinders, start, direction, chart, t))
    return seeks


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Served")
    direction = UP if input["direction"] == "up" else DOWN
    compare(input["requests"], input["cylinders"], input["head"], direction, t)
