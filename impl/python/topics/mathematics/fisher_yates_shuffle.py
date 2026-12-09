"""Fisher-Yates shuffle: put the values in a uniformly random order with one pass of swaps."""

from algoviz import Prng, TracedArray, Tracer


def fisher_yates_shuffle(a: TracedArray, prng: Prng) -> None:
    """Shuffle the array in place so that every ordering is equally likely."""
    for i in range(a.size() - 1, 0, -1):
        a.range("unshuffled part", 0, i)
        j = prng.next_int(i + 1)  # any position of the unshuffled part, i itself included
        a.pointer("j", j)
        a.swap(i, j)
        a.mark(i, "done")
    a.range("unshuffled part", 0, -1)
    a.pointer("j", -1)
    if a.size() > 0:
        a.mark(0, "done")  # the one value left has nowhere else to go


def run(input: dict, t: Tracer) -> None:
    fisher_yates_shuffle(t.array("a", input["values"]), Prng(input["seed"]))
