"""Library sort (gapped insertion sort): keep gaps between the shelved values, so an insertion rarely has to shift far."""

from algoviz import TracedArray, TracedGrid, Tracer


def library_sort(a: TracedArray, shelf: TracedGrid, t: Tracer) -> None:
    """Sort a, using a one-row shelf of 2n slots. After 1, 2, 4, 8, ... insertions the shelved values are
    spread out again with a gap before each, so that later insertions find room nearby."""
    n = a.size()
    full = [False] * shelf.cols()  # which slots of the shelf hold a value
    end = 0  # slots from `end` on are all empty
    shifts = 0  # values moved one slot right to make room
    for i in range(n):
        if i > 0 and i & (i - 1) == 0:
            end = rebalance(shelf, t, full, i)
        a.pointer("next", i)
        x = a.get(i)
        t.set("inserting", x)
        slot = search(shelf, t, full, end, x)
        moved = place(shelf, full, slot, x)
        if moved > 0:
            shifts += moved
            t.set("shifts", shifts)
        end = max(end, slot + 1)
        while end < shelf.cols() and full[end]:
            end += 1
        a.mark(i, "visited")
    a.pointer("next", -1)
    t.set("inserting", None)
    # Take the values off the shelf in order, skipping the gaps.
    t.note("Take the values off the shelf from left to right, skipping the gaps")
    k = 0
    for s in range(shelf.cols()):
        if full[s]:
            value = shelf.get(0, s)
            a.set(k, value)
            a.mark(k, "done")
            k += 1


def rebalance(shelf: TracedGrid, t: Tracer, full: list[bool], count: int) -> int:
    """Spread the `count` shelved values over the first 2 * count slots: value r goes to slot 2r + 1.

    No value ever sits to the right of its new slot, so moving them from the right end leftwards never
    overwrites a value that has not moved yet. Returns the new end of the used part."""
    t.note(f"Shelved so far: {count}. Spread the shelf out, with a gap before each value")
    slots = [s for s in range(len(full)) if full[s]]
    for r in range(count - 1, -1, -1):
        old, new = slots[r], 2 * r + 1
        if old != new:
            value = shelf.get(0, old)
            shelf.clear(0, old)
            full[old] = False
            shelf.set(0, new, value)
            full[new] = True
    return 2 * count


def search(shelf: TracedGrid, t: Tracer, full: list[bool], end: int, x: int) -> int:
    """Binary search the gapped shelf[0..end-1] for the slot that x goes in, after any equal values.

    Every value left of `lo` is at most x and every value from `hi` on is larger. A probe that lands in a
    gap walks right to the nearest value; if there is none before `hi`, the gaps can all be skipped."""
    lo, hi = 0, end
    while lo < hi:
        t.set("search", f"slots {lo} to {hi - 1}")
        mid = lo + (hi - lo) // 2
        probe = mid
        while probe < hi and not full[probe]:
            shelf.get(0, probe)  # an empty slot: look one further right
            probe += 1
        if probe == hi:
            hi = mid  # only gaps from mid to hi
        elif shelf.get(0, probe) <= x:
            lo = probe + 1
        else:
            hi = mid
    t.set("search", None)
    return lo


def place(shelf: TracedGrid, full: list[bool], slot: int, x: int) -> int:
    """Put x into the gap at `slot`, or just before it; if both are taken, shift the run that starts at
    `slot` one place right, into the first gap after it. Returns the number of values shifted."""
    if not full[slot]:
        shelf.set(0, slot, x)
        full[slot] = True
        return 0
    if slot > 0 and not full[slot - 1]:
        shelf.set(0, slot - 1, x)
        full[slot - 1] = True
        return 0
    gap = slot
    while full[gap]:
        gap += 1
    for s in range(gap, slot, -1):
        moved = shelf.get(0, s - 1)
        shelf.set(0, s, moved)
    full[gap] = True
    shelf.set(0, slot, x)
    return gap - slot


def run(input: dict, t: Tracer) -> None:
    values = input["values"]
    a = t.array("a", values)
    shelf = t.table("shelf", ["shelf"], [str(s) for s in range(2 * len(values))])
    library_sort(a, shelf, t)
