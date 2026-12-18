"""Continuous batching: an inference server runs a fixed number of requests side by side, one token
for each of them per step. Static batching fills the slots once and admits nobody until the whole
batch has finished, so a slot whose request ended early sits idle. Continuous batching gives a slot
to the next waiting request in the step it becomes free.

Nothing is generated here: a request is an arrival time and a number of output tokens, both made up."""

from algoviz import TracedGrid, TracedQueue, Tracer

ARRIVES, TOKENS, STATIC, CONTINUOUS = 0, 1, 2, 3  # the rows of the requests table
ROWS = ["arrives", "tokens", "static latency", "continuous latency"]
FREE = -1


def tenths(total: int, count: int) -> str:
    """total / count to one decimal place, written the same way in every language."""
    scaled = (total * 10 + count // 2) // count
    return str(scaled // 10) + "." + str(scaled % 10)


def serve(requests: list[list[int]], slots: int, continuous: bool,
          timeline: TracedGrid, waiting: TracedQueue, summary: TracedGrid, t: Tracer) -> list[int]:
    """Run every request to its end. requests[i] is [arrival step, output tokens]. Returns each one's finishing step."""
    n = len(requests)
    running = [FREE] * slots  # the request in each slot
    left = [tokens for _, tokens in requests]  # tokens each request still has to write
    finished = [0] * n
    arrived = 0
    done = 0
    step = 0
    while done < n:
        t.set("step", step)
        while arrived < n and requests[arrived][0] <= step:
            waiting.push(arrived + 1)
            arrived += 1

        # Admission. Static batching waits until every slot is free; continuous batching fills any free slot.
        batch_over = all(request == FREE for request in running)
        for s in range(slots):
            if running[s] == FREE and (continuous or batch_over) and not waiting.empty():
                running[s] = waiting.pop() - 1

        # One step of the model: every running request writes one token.
        for s in range(slots):
            request = running[s]
            if request != FREE:
                timeline.set(s, step, request + 1)
                left[request] -= 1
                if left[request] == 0:
                    timeline.mark(s, step, "done")
                    finished[request] = step + 1
                    done += 1
                    summary.set(CONTINUOUS if continuous else STATIC, request, finished[request] - requests[request][0])
            elif not waiting.empty():
                timeline.mark(s, step, "rejected")  # a free slot while somebody waits
        for s in range(slots):
            if running[s] != FREE and left[running[s]] == 0:
                running[s] = FREE
        step += 1
    return finished


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Last token of a request")
    t.legend("rejected", "Idle slot while a request waits")
    requests = input["requests"]
    slots = input["slots"]
    n = len(requests)
    numbers = [str(i + 1) for i in range(n)]
    summary = t.table("requests", ROWS, numbers)
    for i in range(n):
        summary.set(ARRIVES, i, requests[i][0])
        summary.set(TOKENS, i, requests[i][1])
    # A first run of each policy without drawing tells how many steps the timelines need.
    quiet = Tracer.none()
    slot_names = [f"slot {s + 1}" for s in range(slots)]
    longest = [""] * (requests[n - 1][0] + sum(request[1] for request in requests))
    horizon = 0
    for continuous in (False, True):
        finished = serve(requests, slots, continuous, quiet.table("timeline", slot_names, longest),
                         quiet.queue("waiting"), quiet.table("requests", ROWS, numbers), quiet)
        horizon = max(horizon, max(finished))
    steps = [str(c) for c in range(horizon)]
    waiting = t.queue("waiting")

    t.note("Static batching: nobody is admitted until every request of the batch has finished")
    static_timeline = t.table("static", slot_names, steps)
    static = serve(requests, slots, False, static_timeline, waiting, summary, t)
    static_total = sum(static[i] - requests[i][0] for i in range(n))
    t.set("static: all finished at", max(static))
    t.set("static: mean latency", tenths(static_total, n))

    t.note("Continuous batching: a free slot is filled in the same step")
    continuous_timeline = t.table("continuous", slot_names, steps)
    continuous = serve(requests, slots, True, continuous_timeline, waiting, summary, t)
    continuous_total = sum(continuous[i] - requests[i][0] for i in range(n))
    t.set("continuous: all finished at", max(continuous))
    t.set("continuous: mean latency", tenths(continuous_total, n))
