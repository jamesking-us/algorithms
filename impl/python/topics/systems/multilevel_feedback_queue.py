"""Multilevel feedback queue: several ready queues, each with a longer quantum than the one above.
A job that uses its whole quantum moves down a queue; one that stops early to wait for I/O
stays where it is; every so often all jobs are boosted back to the top."""

from algoviz import Tracer


def horizon(jobs: list[dict]) -> int:
    """Time enough for every job to finish: the CPU only idles before the last arrival or
    while some job waits for I/O."""
    total = 0
    for job in jobs:
        total = max(total, job["arrival"])
    for job in jobs:
        total += sum(job["bursts"]) + job["io"] * (len(job["bursts"]) - 1)
    return total


def mlfq(jobs: list[dict], quanta: list[int], boost: int, columns: int, t: Tracer) -> list[int]:
    """Run every job to completion. Row j of the Gantt chart shows, in each time unit job j runs,
    the queue it was taken from. A boost every `boost` units (0 for never) lifts every job to
    queue 0. Return each job's completion time."""
    n = len(jobs)
    levels = len(quanta)
    gantt = t.table("gantt", [f"P{j + 1}" for j in range(n)], [str(time) for time in range(columns)])
    queues = [t.queue(f"queue {k}") for k in range(levels)]
    level = [0] * n  # the queue each job belongs to
    burst = [0] * n  # which of its CPU bursts each job is on
    left = [job["bursts"][0] for job in jobs]  # units left in the current burst
    wake = [-1] * n  # when a job waiting for I/O becomes ready again, or -1
    completion = [0] * n
    time = 0
    finished = 0
    running = -1  # the job on the CPU, or -1
    used = 0  # units of its quantum the running job has used
    while finished < n:
        if boost > 0 and time > 0 and time % boost == 0:
            t.note(f"Time {time}: priority boost, every job goes back to queue 0")
            for k in range(1, levels):
                while not queues[k].empty():
                    lifted = queues[k].pop()
                    queues[0].push(lifted)
            level = [0] * n
            used = 0
        for j in range(n):
            if jobs[j]["arrival"] == time or wake[j] == time:  # arrives, or its I/O is done
                wake[j] = -1
                queues[level[j]].push(j + 1)
        # A job in a higher queue takes the CPU at once; the running job keeps its queue.
        if running >= 0:
            for k in range(level[running]):
                if not queues[k].empty():
                    t.note(f"A job is waiting in queue {k}, above P{running + 1}: preempt P{running + 1}")
                    queues[level[running]].push(running + 1)
                    running = -1
                    break
        if running < 0:
            for k in range(levels):
                if not queues[k].empty():
                    running = queues[k].pop() - 1
                    used = 0
                    break
        if running < 0:
            time += 1  # every job is waiting for I/O or has not arrived
            continue

        gantt.set(running, time, level[running])
        gantt.mark(running, time, "visited")
        left[running] -= 1
        used += 1
        time += 1
        job = jobs[running]
        if left[running] == 0:
            burst[running] += 1
            if burst[running] == len(job["bursts"]):
                gantt.mark(running, time - 1, "done")
                completion[running] = time
                finished += 1
            else:
                # It gives up the CPU to wait for I/O, so it stays in its queue.
                left[running] = job["bursts"][burst[running]]
                wake[running] = time + job["io"]
                if burst[running] == 1:
                    t.note(f"P{running + 1} stops to wait for I/O, so it stays in queue {level[running]}")
            running = -1
        elif used == quanta[level[running]]:
            if level[running] < levels - 1:
                level[running] += 1
                t.note(f"P{running + 1} used its whole quantum of {used}: down to queue {level[running]}")
            queues[level[running]].push(running + 1)
            running = -1
    return completion


def run(input: dict, t: Tracer) -> None:
    jobs = input["jobs"]
    quanta = input["quanta"]
    boost = input["boost"]
    t.set("quanta", " ".join(str(q) for q in quanta))
    if boost > 0:
        t.set("boost every", boost)
    else:
        t.set("boost every", "never")
    # A first run that records nothing finds how many time units the chart needs.
    end = max(mlfq(jobs, quanta, boost, horizon(jobs), Tracer.none()))
    mlfq(jobs, quanta, boost, end, t)
