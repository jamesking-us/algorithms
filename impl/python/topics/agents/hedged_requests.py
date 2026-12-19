"""Hedged requests: a service usually answers quickly and now and then very slowly. Send a request, and
if no answer has come after a short delay send a second copy and take whichever answers first. The
slow tail of the latency distribution all but disappears, for a few percent more requests when the
delay is a high percentile of the usual latency. The service is a stand-in: every latency is drawn from
the shared Prng, and a slow period makes every copy slow."""

from algoviz import Prng, TracedPlane, TracedPlot, Tracer

DETAILED = 10  # requests drawn on the timeline
CHARTED = [50, 55, 60, 65, 70, 75, 80, 85, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100]  # percentiles on the chart
P50, P95, P99, COPIES = 0, 1, 2, 3  # the columns of the summary table
NO_HEDGE = -1


def service_latency(spec: dict, slow_period: bool, prng: Prng) -> int:
    """A stand-in for one call to the service: how long it takes to answer, in milliseconds. Most calls
    are fast; `slow_percent` of them, and all of them during a slow period, are slow."""
    slow = prng.next_int(100) < spec["slow_percent"]
    if slow or slow_period:
        return spec["slow_from"] + prng.next_int(spec["slow_to"] - spec["slow_from"] + 1)
    return spec["fast_from"] + prng.next_int(spec["fast_to"] - spec["fast_from"] + 1)


def percentile(values: list[int], p: int) -> int:
    """The p-th percentile by nearest rank: the smallest value with at least p percent of the values at
    or below it."""
    ordered = sorted(values)
    rank = (p * len(ordered) + 99) // 100
    return ordered[max(rank, 1) - 1]


def hedged(first: int, second: int, delay: int) -> int:
    """When the answer arrives if a second copy goes out `delay` after the first, unless the first has
    answered by then."""
    if delay == NO_HEDGE or first <= delay:
        return first
    return min(first, delay + second)


def draw_timeline(plane: TracedPlane, first: list[int], second: list[int], delay: int, start: int, t: Tracer) -> None:
    """Draw up to DETAILED requests from `start` on, one to a row: each copy as a line from when it is
    sent to when it would answer, and a diamond where the answer that is used arrives."""
    right = plane.x_max()
    count = min(DETAILED, len(first) - start)
    if delay > 0:
        plane.path("hedge delay", [(float(delay), 0.4), (float(delay), DETAILED + 0.6)], False, "pivot")
    explained = False
    for k in range(count):
        i = start + k
        y = float(DETAILED - k)
        plane.path(f"request {i + 1}", [(0.0, y), (min(float(first[i]), right), y)], False, "active")
        answer = hedged(first[i], second[i], delay)
        if delay != NO_HEDGE and first[i] > delay:
            plane.path(f"second copy of request {i + 1}",
                       [(float(delay), y - 0.35), (min(float(delay + second[i]), right), y - 0.35)], False, "frontier")
        won_by_second = answer < first[i]
        point = plane.add(min(float(answer), right), y - 0.35 if won_by_second else y, f"{answer} ms", "diamond")
        plane.mark(point, "done")
        if won_by_second and not explained and delay > 0:
            explained = True
            t.note(f"Request {i + 1}: no answer after {delay} ms, so a second copy goes out. It answers at "
                   f"{answer} ms; the first copy would have taken {first[i]} ms")


def draw_percentiles(chart: TracedPlot, plain: list[int], raced: list[int], hedging: bool) -> None:
    """Draw the latency at each charted percentile, without hedging and with it."""
    for p in CHARTED:
        chart.add("without hedging", p, float(percentile(plain, p)))
        if hedging:
            chart.add("with hedging", p, float(percentile(raced, p)))


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "First copy")
    t.legend("frontier", "Second copy")
    t.legend("done", "The answer that is used")
    t.legend("pivot", "Hedge delay")
    n = input["requests"]
    prng = Prng(input["seed"])
    first = []
    second = []
    for i in range(n):
        slow_period = input["slow_period_from"] <= i < input["slow_period_to"]
        first.append(service_latency(input["service"], slow_period, prng))
        second.append(service_latency(input["service"], slow_period, prng))

    # When to send the second copy: a fixed delay, or a percentile of what one copy takes.
    delay = input["hedge_delay"]
    if input["hedge_percentile"] > 0:
        delay = percentile(first, input["hedge_percentile"])
        t.set("hedge delay (ms)", delay)
        t.note(f"{input['hedge_percentile']}% of single requests answer within {delay} ms: wait that long before "
               f"sending a second copy")
    elif delay != NO_HEDGE:
        t.set("hedge delay (ms)", delay)
    raced = [hedged(first[i], second[i], delay) for i in range(n)]

    plane = t.plane("timeline", input["plane"])
    draw_timeline(plane, first, second, delay, input["detail_from"], t)

    t.set("requests", n)
    hedging = delay != NO_HEDGE
    chart = t.plot("latency by percentile", ["without hedging", "with hedging"] if hedging else ["without hedging"],
                   "percentile", "milliseconds")
    t.note(f"The chart reads percentiles off all {n} requests: the point above 95 is the time within which 95% of "
           f"them were answered. The slow tail is the climb at the right-hand end")
    draw_percentiles(chart, first, raced, hedging)

    summary = t.table("summary", ["without hedging", "with hedging"] if hedging else ["without hedging"],
                      ["p50", "p95", "p99", "copies sent"])
    summary.set(0, P50, percentile(first, 50))
    summary.set(0, P95, percentile(first, 95))
    summary.set(0, P99, percentile(first, 99))
    summary.set(0, COPIES, n)
    if delay == NO_HEDGE:
        t.note(f"Half the requests answer within {percentile(first, 50)} ms, but one in a hundred takes "
               f"{percentile(first, 99)} ms or more: the tail, not the median, is what a user of many calls feels")
        return
    extra = 0
    wasted = 0  # second copies sent during the slow period
    for i in range(n):
        if first[i] > delay:
            extra += 1
            if input["slow_period_from"] <= i < input["slow_period_to"]:
                wasted += 1
    summary.set(1, P50, percentile(raced, 50))
    summary.set(1, P95, percentile(raced, 95))
    summary.set(1, P99, percentile(raced, 99))
    summary.set(1, COPIES, n + extra)
    t.set("extra load", f"{(200 * extra + n) // (2 * n)}%")
    before, after = percentile(first, 50), percentile(raced, 50)
    median = f"stays at {after} ms" if after == before else f"goes from {before} ms to {after} ms"
    t.note(f"{extra} second copies for {n} requests. The 99th percentile goes from {percentile(first, 99)} ms to "
           f"{percentile(raced, 99)} ms and the median {median}")
    if wasted > 0:
        t.note(f"{wasted} of the second copies went out during the slow period, when a second copy is as slow as the "
               f"first: they bought almost nothing and added load to a service already in trouble")
