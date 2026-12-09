"""Combinations: every way to choose k of n values, by backtracking, skipping branches that cannot reach k."""

from algoviz import TracedArray, TracedStack, Tracer


def combinations(a: TracedArray, t: Tracer, k: int) -> list[list[int]]:
    """Return every k-element subset of the values, each in the order the values appear."""
    chosen = t.stack("chosen")
    found: list[list[int]] = []
    choose(a, t, chosen, k, 0, [], found)
    a.range("candidates", 0, -1)
    return found


def choose(a: TracedArray, t: Tracer, chosen: TracedStack, k: int, start: int, picked: list[int],
           found: list[list[int]]) -> None:
    """The values in `picked` are chosen. Choose the rest from positions start and later."""
    need = k - len(picked)
    t.enter("choose", start=start, need=need)
    if need == 0:
        found.append(list(picked))  # k values chosen: one combination
        t.set("combinations", len(found))
        t.set("latest", ", ".join(str(value) for value in picked))
        t.exit()
        return
    n = a.size()
    a.range("candidates", start, n - 1)
    for i in range(start, n):
        if n - i < need:
            # Prune: fewer values are left than are still needed, so no choice from here can succeed.
            a.range("too few left", i, n - 1)
            a.range("too few left", 0, -1)
            break
        value = a.get(i)
        picked.append(value)
        chosen.push(value)
        a.mark(i, "path")
        choose(a, t, chosen, k, i + 1, picked, found)
        a.range("candidates", start, n - 1)
        picked.pop()  # undo the choice, so the next value takes its place
        chosen.pop()
        a.mark(i, "idle")
    t.exit()


def run(input: dict, t: Tracer) -> None:
    a = t.array("values", input["values"])
    t.legend("path", "Chosen")
    combinations(a, t, input["k"])
