"""Bogosort: shuffle the values at random until they happen to come out in order."""

from algoviz import Prng, TracedArray, Tracer


def bogosort(a: TracedArray, prng: Prng, t: Tracer, max_shuffles: int) -> bool:
    """Shuffle a until it is sorted, giving up after max_shuffles shuffles. Returns whether it is sorted."""
    shuffles = 0
    while not is_sorted(a):
        if shuffles == max_shuffles:
            t.note(f"Still not sorted after {max_shuffles} shuffles: giving up")
            return False
        shuffle(a, prng)
        shuffles += 1
        t.set("shuffles", shuffles)
    for i in range(a.size()):
        a.mark(i, "done")
    return True


def is_sorted(a: TracedArray) -> bool:
    """Is every value at most the one after it? Stops at the first pair out of order."""
    for i in range(a.size() - 1):
        if a.less(i + 1, i):
            return False
    return True


def shuffle(a: TracedArray, prng: Prng) -> None:
    """Fisher-Yates, so every order is equally likely: position i swaps with a random position up to i."""
    for i in range(a.size() - 1, 0, -1):
        j = prng.next_int(i + 1)
        if j != i:
            a.swap(i, j)


def run(input: dict, t: Tracer) -> None:
    bogosort(t.array("a", input["values"]), Prng(input["seed"]), t, input["max_shuffles"])
