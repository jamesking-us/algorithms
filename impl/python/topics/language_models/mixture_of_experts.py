"""Mixture-of-experts routing: a layer holds several expert networks, and a small gate scores every
expert for every token. Each token is sent only to its two best experts, whose gate weights are
renormalised to add up to 1. If the gate favours one expert that expert does almost all the work;
a capacity limit sends the overflow to each token's next choice and evens the load.

The gate scores are given in the input and the experts themselves are not run: the routing is the
real mechanism, the numbers are made up."""

import math

from algoviz import TracedArray, TracedGrid, Tracer, fmath

TOP = 2  # experts per token


def ranking(scores: list[float]) -> list[int]:
    """The experts from highest gate score to lowest; equal scores keep their order."""
    order: list[int] = []
    for e in range(len(scores)):
        at = len(order)
        while at > 0 and scores[order[at - 1]] < scores[e]:
            at -= 1
        order.insert(at, e)
    return order


def weights_of(scores: list[float], chosen: list[int]) -> list[int]:
    """A softmax over the chosen experts only, in whole percent that add up to 100."""
    if len(chosen) == 0:
        return []
    raised = [fmath.exp(scores[e] - scores[chosen[0]]) for e in chosen]
    total = 0.0
    for value in raised:
        total += value
    percent = [math.floor(value / total * 100.0 + 0.5) for value in raised]
    percent[0] += 100 - sum(percent)  # rounding may leave the sum one off: the best expert absorbs it
    return percent


def route(gate: TracedGrid, names: list[str], capacity: int, weights: TracedGrid, load: TracedArray,
          t: Tracer) -> list[list[int]]:
    """Send each token, in order, to its best experts that still have room. Returns each token's experts."""
    tokens = gate.rows()
    experts = gate.cols()
    counts = [0] * experts
    routes: list[list[int]] = []
    moved = 0
    dropped = 0
    for i in range(tokens):
        t.set("token", names[i])
        scores = [gate.real_value(i, e) for e in range(experts)]
        chosen: list[int] = []
        overflowed = False
        for e in ranking(scores):
            if len(chosen) == TOP:
                break
            if capacity > 0 and counts[e] == capacity:
                gate.mark(i, e, "rejected")  # this expert is full: fall through to the next choice
                overflowed = True
                continue
            chosen.append(e)
            gate.mark(i, e, "frontier" if overflowed else "done")
            counts[e] += 1
            load.set(e, counts[e])
        if overflowed:
            moved += 1
            t.set("tokens moved to a later choice", moved)
        if len(chosen) < TOP:
            dropped += TOP - len(chosen)
            t.set("places left unfilled", dropped)
        percent = weights_of(scores, chosen)
        for k in range(len(chosen)):
            weights.set(i, chosen[k], percent[k])
        routes.append(chosen)
    return routes


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "One of the token's two best experts")
    t.legend("rejected", "Expert full")
    t.legend("frontier", "A later choice, taken after an overflow")
    t.legend("pivot", "Busiest expert")
    gate = t.grid("gate scores", input["gate"])
    tokens = input["gate"]["row_labels"]
    experts = input["gate"]["col_labels"]
    weights = t.table("weights in percent", tokens, experts)
    load = t.array("tokens per expert", [0] * len(experts))
    capacity = input["capacity"]
    if capacity > 0:
        t.set("capacity per expert", capacity)
    routes = route(gate, tokens, capacity, weights, load, t)
    busiest = 0
    for e in range(len(experts)):
        if load.peek(e) > load.peek(busiest):
            busiest = e
    slots = sum(len(chosen) for chosen in routes)
    if load.peek(busiest) * len(experts) > slots:
        load.mark(busiest, "pivot")
    t.note(f"{experts[busiest]} handles {load.peek(busiest)} of the {slots} token-expert pairs; "
           f"an even split would give each expert {slots // len(experts)}"
           + ("" if slots % len(experts) == 0 else f" or {slots // len(experts) + 1}"))
