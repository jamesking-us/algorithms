"""Token bucket rate limiting: a bucket holds up to `capacity` tokens and gains `rate` tokens at
every tick. A request takes a token and is let through; when the bucket is empty it is dropped.
Quiet ticks save tokens up to the capacity, so the capacity is the largest burst let through."""

from algoviz import Tracer


def limit(capacity: int, rate: int, requests: list[int], t: Tracer) -> list[int]:
    """Serve requests[k] requests at tick k, starting with a full bucket. Return how many were
    accepted at each tick."""
    bucket = t.array("bucket", [1] * capacity)  # one slot per token the bucket can hold
    ticks = t.table("ticks", ["requests", "accepted", "dropped", "tokens"], [str(k) for k in range(len(requests))])
    chart = t.plot("over time", ["tokens", "requests", "accepted"], "tick", "count")
    tokens = capacity
    accepted_at = []
    warned = False  # the first drop gets a note
    for now in range(len(requests)):
        # Refill: `rate` tokens a tick, but never more than the bucket holds.
        added = 0
        while added < rate and tokens < capacity:
            bucket.set(tokens, 1)
            tokens += 1
            added += 1

        arriving = requests[now]
        ticks.set(0, now, arriving)
        accepted = 0
        for _ in range(arriving):
            if tokens > 0:
                tokens -= 1  # the request spends a token and goes through
                bucket.extent(tokens, capacity)
                accepted += 1
        dropped = arriving - accepted
        if dropped > 0 and not warned:
            t.note(f"The bucket ran dry at tick {now}: {dropped} of {arriving} requests are dropped")
            warned = True
        ticks.set(1, now, accepted)
        ticks.set(2, now, dropped)
        ticks.set(3, now, tokens)
        if accepted > 0:
            ticks.mark(1, now, "target")
        if dropped > 0:
            ticks.mark(2, now, "rejected")
        chart.add("tokens", now, tokens)
        chart.add("requests", now, arriving)
        chart.add("accepted", now, accepted)
        accepted_at.append(accepted)
    t.set("accepted", sum(accepted_at))
    t.set("dropped", sum(requests) - sum(accepted_at))
    return accepted_at


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Accepted")
    t.legend("rejected", "Dropped")
    limit(input["capacity"], input["rate"], input["requests"], t)
