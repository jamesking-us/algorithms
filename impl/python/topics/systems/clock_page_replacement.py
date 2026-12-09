"""Clock page replacement: the frames form a circle with a hand. Each frame has a reference bit
that a use sets; to find a victim the hand sweeps round, clearing set bits, and evicts the first
page whose bit is already clear."""

from algoviz import Tracer


def lru_faults(references: list[int], frame_count: int) -> int:
    """The faults LRU takes on the same references, for comparison. Untraced."""
    recent: list[int] = []  # least recently used first
    faults = 0
    for page in references:
        if page in recent:
            recent.remove(page)
        else:
            faults += 1
            if len(recent) == frame_count:
                recent.pop(0)
        recent.append(page)
    return faults


def clock(references: list[int], frame_count: int, t: Tracer) -> int:
    """Serve every reference with the clock policy. Pages are numbered 0 to 9, so the
    references can be shown as a string of digits. Return the number of faults."""
    trace = t.text("references", "".join(str(page) for page in references))
    frames = t.array("frames", [0] * frame_count)
    bits = t.array("reference bits", [0] * frame_count)
    frames.extent(0, frame_count)  # every frame starts empty
    bits.extent(0, frame_count)
    hand = 0
    loaded = 0
    faults = 0
    frames.pointer("hand", hand)
    bits.pointer("hand", hand)
    for now in range(len(references)):
        trace.pointer("now", now)
        page = int(trace.get(now))
        frame = -1
        for f in range(loaded):
            if frames.peek(f) == page:
                frame = f
                break
        if frame >= 0:
            bits.set(frame, 1)  # a hit only sets the bit: no list to reorder, unlike LRU
            trace.mark(now, "target")
            continue

        faults += 1
        t.set("faults", faults)
        trace.mark(now, "frontier")
        if loaded < frame_count:
            loaded += 1  # an empty frame is still free: the hand is on it
        else:
            while bits.get(hand) == 1:
                bits.set(hand, 0)  # a second chance: clear the bit and move on
                hand = (hand + 1) % frame_count
                frames.pointer("hand", hand)
                bits.pointer("hand", hand)
            t.note(f"Evict page {frames.peek(hand)}: its reference bit is clear")
        frames.set(hand, page)
        bits.set(hand, 1)
        hand = (hand + 1) % frame_count
        frames.pointer("hand", hand)
        bits.pointer("hand", hand)
    trace.pointer("now", -1)
    return faults


def run(input: dict, t: Tracer) -> None:
    references = input["references"]
    frame_count = input["frames"]
    t.set("LRU faults", lru_faults(references, frame_count))
    clock(references, frame_count, t)
