"""Linear search: look at every element in turn until the target turns up."""

from algoviz import TracedArray, Tracer


def linear_search(a: TracedArray, t: Tracer, target: int) -> int:
    """Return the index of the first element equal to target, or -1 if there is none."""
    t.set("target", target)
    for i in range(a.size()):
        a.pointer("i", i)
        if a.get(i) == target:
            a.mark(i, "path")
            return i
        a.mark(i, "rejected")
    a.pointer("i", -1)
    t.note("Every element was checked: the target is not in the array")
    return -1


def run(input: dict, t: Tracer) -> None:
    linear_search(t.array("a", input["values"]), t, input["target"])
