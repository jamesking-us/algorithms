"""Round-robin scheduling: each ready job in turn gets the CPU for at most one quantum, then
goes to the back of the queue."""

from algoviz import Tracer


def finish_time(jobs: list[list[int]]) -> int:
    """When the last job finishes: the CPU idles only while no job has arrived."""
    time = 0
    for arrival, burst in sorted(jobs):
        time = max(time, arrival) + burst
    return time


def admit(jobs: list[list[int]], time: int, ready) -> None:
    """Jobs that arrive at this time join the back of the ready queue, in input order."""
    for j in range(len(jobs)):
        if jobs[j][0] == time:
            ready.push(j + 1)


def round_robin(jobs: list[list[int]], quantum: int, t: Tracer) -> tuple[list[int], int]:
    """Run every job to completion. Row j of the Gantt chart shows, in each time unit job j runs,
    how much work it has left. Return each job's completion time and the number of context switches."""
    n = len(jobs)
    gantt = t.table("gantt", [f"P{j + 1}" for j in range(n)], [str(time) for time in range(finish_time(jobs))])
    ready = t.queue("ready")
    remaining = [burst for _, burst in jobs]
    completion = [0] * n
    time = 0
    finished = 0
    last = -1  # the job that ran most recently
    switches = 0
    t.set("context switches", switches)
    admit(jobs, time, ready)
    while finished < n:
        if ready.empty():
            time += 1  # nothing is ready: the CPU idles
            admit(jobs, time, ready)
            continue
        job = ready.pop() - 1
        if last >= 0 and last != job:
            switches += 1  # save one job's registers, load another's
            t.set("context switches", switches)
        last = job

        for _ in range(min(quantum, remaining[job])):
            remaining[job] -= 1
            gantt.set(job, time, remaining[job])
            gantt.mark(job, time, "visited")
            time += 1
            admit(jobs, time, ready)  # a job arriving now queues ahead of the one being preempted

        if remaining[job] > 0:
            ready.push(job + 1)  # the quantum is used up: back of the queue
        else:
            gantt.mark(job, time - 1, "done")
            completion[job] = time
            finished += 1

    total = 0
    for j in range(n):
        total += completion[j] - jobs[j][0]
    t.set("average turnaround", total / n)
    return completion, switches


def run(input: dict, t: Tracer) -> None:
    t.set("quantum", input["quantum"])
    round_robin([[arrival, burst] for arrival, burst in input["jobs"]], input["quantum"], t)
