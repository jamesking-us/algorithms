"""TCP congestion control: the sender keeps a congestion window, cwnd, of segments it may have in
flight in one round trip. Slow start doubles it every round trip until it reaches ssthresh;
congestion avoidance then adds one segment a round trip. Three duplicate acknowledgements mean one
segment was lost but later ones got through: Reno halves the window (fast recovery), Tahoe starts
again from one. A timeout means nothing got through: back to one segment and slow start."""

from algoviz import Tracer

CWND, SSTHRESH = 0, 1  # the rows of the window table


def congestion_control(rtts: int, ssthresh: int, capacity: int, timeouts: list[int], variant: str,
                       t: Tracer) -> list[int]:
    """Run for `rtts` round trips and return the window used in each. The path drops segments when
    more than `capacity` are in flight; a timeout happens in the round trips listed in `timeouts`.
    variant is "reno" or "tahoe"."""
    window = t.table("window", ["cwnd", "ssthresh"], [str(r) for r in range(1, rtts + 1)])
    chart = t.plot("congestion window", ["cwnd", "ssthresh"], "round trip", "segments")
    cwnd = 1
    used = []
    sent = 0
    avoiding = False  # in congestion avoidance rather than slow start
    for r in range(1, rtts + 1):
        column = r - 1
        window.set(CWND, column, cwnd)
        window.set(SSTHRESH, column, ssthresh)
        chart.add("cwnd", r, cwnd)
        chart.add("ssthresh", r, ssthresh)
        used.append(cwnd)
        sent += cwnd
        t.set("segments sent", sent)
        if r in timeouts:
            window.mark(CWND, column, "pivot")
            ssthresh = max(cwnd // 2, 2)
            t.note(f"Timeout in round trip {r}: no acknowledgements came back. ssthresh = {ssthresh}, "
                   "and cwnd starts again from 1")
            cwnd = 1
            avoiding = False
        elif cwnd > capacity:
            window.mark(CWND, column, "rejected")
            ssthresh = max(cwnd // 2, 2)
            if variant == "reno":
                t.note(f"{cwnd} segments overflow the path: three duplicate acknowledgements. "
                       f"Fast recovery halves cwnd to ssthresh = {ssthresh}")
                cwnd = ssthresh
                avoiding = True
            else:
                t.note(f"{cwnd} segments overflow the path: three duplicate acknowledgements. "
                       f"ssthresh = {ssthresh}, and Tahoe starts again from 1")
                cwnd = 1
                avoiding = False
        elif cwnd < ssthresh:
            window.mark(CWND, column, "frontier")
            cwnd = min(2 * cwnd, ssthresh)  # every acknowledgement adds a segment: doubling
        else:
            window.mark(CWND, column, "visited")
            if not avoiding:
                t.note(f"cwnd has reached ssthresh = {ssthresh}: congestion avoidance adds one segment "
                       "a round trip")
                avoiding = True
            cwnd += 1
    return used


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Slow start")
    t.legend("visited", "Congestion avoidance")
    t.legend("rejected", "Three duplicate acks")
    t.legend("pivot", "Timeout")
    congestion_control(input["rtts"], input["ssthresh"], input["capacity"], input["timeouts"], input["variant"], t)
