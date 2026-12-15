"""Retry with exponential backoff and jitter: clients call a service that accepts only `capacity` calls
per time step and rejects the rest. A rejected client tries again later, and how much later is the whole
question: at once, after a fixed delay, after a delay that doubles with every rejection, or after a random
part of that doubling delay (jitter), which is what stops clients that failed together from returning
together."""

from algoviz import Prng, TracedGrid, TracedPlot, Tracer


def wait_steps(strategy: str, rejections: int, base: int, limit: int, prng: Prng) -> int:
    """How many steps a client waits after its `rejections`-th rejection in a row."""
    if strategy == "immediate":
        return 1
    if strategy == "fixed":
        return base
    window = base  # base, 2 * base, 4 * base, ... but never more than `limit`
    for _ in range(rejections - 1):
        if window >= limit:
            break
        window *= 2
    window = min(window, limit)
    if strategy == "exponential":
        return window
    return 1 + prng.next_int(window)  # full jitter: anywhere in the window, chosen at random


def simulate(arrivals: list[int], capacity: int, steps: int, strategy: str, base: int, limit: int, prng: Prng,
             timeline: TracedGrid, chart: TracedPlot, t: Tracer) -> tuple[list[int], int]:
    """Run `steps` time steps. Client c makes its first call at step arrivals[c]; in each step the service
    serves the first `capacity` callers, lowest client number first. Return the step at which each client
    was served (-1 if it never was) and the number of rejected calls."""
    clients = len(arrivals)
    next_call = list(arrivals)
    rejections = [0] * clients
    served_at = [-1] * clients
    wasted = 0
    for step in range(steps):
        calls = 0
        for client in range(clients):
            if served_at[client] >= 0 or next_call[client] != step:
                continue
            calls += 1
            timeline.set(client, step, rejections[client] + 1)  # which attempt this is
            if calls <= capacity:
                served_at[client] = step
                timeline.mark(client, step, "done")
            else:
                wasted += 1
                rejections[client] += 1
                next_call[client] = step + wait_steps(strategy, rejections[client], base, limit, prng)
                timeline.mark(client, step, "rejected")
        chart.add("calls", step, calls)
        if calls > capacity:
            t.set("rejected calls", wasted)
    return served_at, wasted


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Served")
    t.legend("rejected", "Rejected")
    arrivals = input["arrivals"]
    steps = input["steps"]
    capacity = input["capacity"]
    timeline = t.table("calls", [f"client {c + 1}" for c in range(len(arrivals))], [str(s) for s in range(steps)])
    chart = t.plot("load", ["calls", "capacity"], "step", "calls in the step")
    chart.add("capacity", 0, capacity)  # a level line to compare the load against
    chart.add("capacity", steps - 1, capacity)
    t.set("rejected calls", 0)
    served_at, wasted = simulate(arrivals, capacity, steps, input["strategy"], input["base"], input["limit"],
                                 Prng(input["seed"]), timeline, chart, t)
    served = 0
    last = 0
    for step in served_at:
        if step >= 0:
            served += 1
            last = max(last, step)
    if served == len(arrivals):
        t.note(f"All {served} clients were served by step {last}, at the price of {wasted} rejected calls")
    else:
        t.note(f"After {steps} steps {served} of {len(arrivals)} clients have been served, "
               f"at the price of {wasted} rejected calls")
