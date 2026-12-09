"""Page replacement: when a page is needed and every frame is full, FIFO evicts the page loaded
longest ago, LRU the page used longest ago, and the optimal policy the page not needed for the
longest time to come."""

from algoviz import Tracer

POLICIES = ["FIFO", "LRU", "optimal"]


def next_use(references: list[int], now: int, page: int) -> int:
    """The next position after `now` at which `page` is referenced, or len(references) if never."""
    for i in range(now + 1, len(references)):
        if references[i] == page:
            return i
    return len(references)


def simulate(policy: str, references: list[int], frame_count: int, t: Tracer) -> int:
    """Serve every reference under one policy. Column i of the table shows the frames after
    reference i, with a fault or a hit marked. Return the number of faults."""
    table = t.table(policy, [f"frame {f}" for f in range(frame_count)], [str(page) for page in references])
    order = t.queue("FIFO queue") if policy == "FIFO" else None  # pages in the order they were loaded
    pages = [-1] * frame_count  # the page in each frame, or -1 for an empty frame
    last_used = [0] * frame_count  # for LRU: when each frame's page was last referenced
    faults = 0
    for now in range(len(references)):
        page = references[now]
        frame = -1
        for f in range(frame_count):
            if pages[f] == page:
                frame = f
                break
        hit = frame >= 0
        if not hit:
            faults += 1
            t.set(f"{policy} faults", faults)
            for f in range(frame_count):
                if pages[f] < 0:
                    frame = f  # an empty frame needs no eviction
                    break
            if frame < 0:
                frame = victim(policy, references, now, pages, last_used, order, t)
            pages[frame] = page
            if order is not None:
                order.push(page)
        last_used[frame] = now

        for f in range(frame_count):  # draw this step's column
            if pages[f] >= 0:
                table.set(f, now, pages[f])
        table.mark(frame, now, "target" if hit else "frontier")  # a hit finds its page; a fault brings one in
    return faults


def victim(policy: str, references: list[int], now: int, pages: list[int], last_used: list[int], order, t: Tracer) -> int:
    """The frame whose page is evicted. Every frame is full."""
    frame_count = len(pages)
    if policy == "FIFO":
        oldest = order.pop()
        return pages.index(oldest)
    if policy == "LRU":
        frame = 0
        for f in range(1, frame_count):
            if last_used[f] < last_used[frame]:
                frame = f
        t.note(f"Evict page {pages[frame]}: its last use, at reference {last_used[frame]}, is the oldest")
        return frame
    frame = 0
    farthest = next_use(references, now, pages[0])
    for f in range(1, frame_count):
        upcoming = next_use(references, now, pages[f])
        if upcoming > farthest:
            frame = f
            farthest = upcoming
    if farthest == len(references):
        t.note(f"Evict page {pages[frame]}: it is never needed again")
    else:
        t.note(f"Evict page {pages[frame]}: it is next needed at reference {farthest}, the furthest ahead")
    return frame


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Fault")
    t.legend("target", "Hit")
    for policy in POLICIES:
        simulate(policy, input["references"], input["frames"], t)
