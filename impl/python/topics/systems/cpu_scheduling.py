"""CPU scheduling: first come first served, shortest job first and shortest remaining time
first, run on the same jobs and drawn as one Gantt chart."""

from algoviz import Tracer

POLICIES = ["FCFS", "SJF", "SRTF"]


def finish_time(jobs: list[list[int]]) -> int:
    """When the last job finishes. None of the three policies idles while a job is waiting,
    so it is the same for all of them."""
    time = 0
    for arrival, burst in sorted(jobs):
        time = max(time, arrival) + burst
    return time


def priority(policy: str, arrival: int, burst: int, remaining: int) -> int:
    """The key the ready queue is ordered by: what each policy means by "next"."""
    if policy == "FCFS":
        return arrival
    if policy == "SJF":
        return burst
    return remaining


def schedule(jobs: list[list[int]], row: int, gantt, waiting, turnarounds, ready, t: Tracer) -> list[int]:
    """Run every job to completion under policy number `row`, one time unit at a time, writing
    the job that holds the CPU into that row of the Gantt chart and each job's times into that
    column of the two tables. Return each job's waiting time."""
    policy = POLICIES[row]
    n = len(jobs)
    remaining = [burst for _, burst in jobs]
    waits = [0] * n
    time = 0
    running = -1  # the job on the CPU, or -1
    finished = 0
    while finished < n:
        for j in range(n):
            if jobs[j][0] == time:  # job j arrives: it joins the ready queue
                ready.push(j + 1, priority(policy, jobs[j][0], jobs[j][1], remaining[j]))
        # Only SRTF takes the CPU away from a running job, and only for strictly less work left.
        if running >= 0 and policy == "SRTF" and not ready.empty() and ready.min_priority() < remaining[running]:
            t.note(f"The front of the ready queue needs {ready.min_priority()} units, fewer than the {remaining[running]} P{running + 1} has left: preempt P{running + 1}")
            ready.push(running + 1, remaining[running])
            running = -1
        if running < 0 and not ready.empty():
            running = ready.pop() - 1
        if running < 0:
            time += 1  # nothing has arrived: the CPU idles
            continue

        gantt.set(row, time, running + 1)
        gantt.mark(row, time, "visited")
        remaining[running] -= 1
        time += 1
        if remaining[running] == 0:
            arrival, burst = jobs[running]
            turnaround = time - arrival
            waits[running] = turnaround - burst  # time spent ready but not running
            gantt.mark(row, time - 1, "done")
            waiting.set(running, row, waits[running])
            turnarounds.set(running, row, turnaround)
            finished += 1
            running = -1
    t.set(f"{policy} average wait", sum(waits) / n)
    return waits


def compare(jobs: list[list[int]], t: Tracer) -> list[list[int]]:
    """Schedule the jobs under each policy in turn. Return the waiting times, one list per policy."""
    n = len(jobs)
    waiting = t.table("waiting time", [f"P{j + 1} arrives at {jobs[j][0]}, needs {jobs[j][1]}" for j in range(n)], POLICIES)
    turnarounds = t.table("turnaround time", [f"P{j + 1}" for j in range(n)], POLICIES)
    gantt = t.table("gantt", POLICIES, [str(time) for time in range(finish_time(jobs))])
    ready = t.priority_queue("ready")

    waits = []
    explanations = [
        "First come, first served: the ready queue is ordered by arrival time",
        "Shortest job first: ordered by burst length, and a running job is never interrupted",
        "Shortest remaining time first: ordered by time left, and a newcomer with less left preempts",
    ]
    for row in range(len(POLICIES)):
        t.note(explanations[row])
        waits.append(schedule(jobs, row, gantt, waiting, turnarounds, ready, t))
    return waits


def run(input: dict, t: Tracer) -> None:
    compare([[arrival, burst] for arrival, burst in input["jobs"]], t)
