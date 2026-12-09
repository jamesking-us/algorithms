"""Tower of Hanoi: move a tower of discs to another peg, one disc at a time, never onto a smaller disc."""

from algoviz import TracedPegs, Tracer

NAMES = ["A", "B", "C"]


def hanoi(pegs: TracedPegs, t: Tracer, discs: int, source: int, target: int, spare: int) -> None:
    """Move the top `discs` discs from `source` to `target`, resting discs on `spare` along the way."""
    if discs == 0:
        return
    t.enter("hanoi", discs=discs, source=NAMES[source], target=NAMES[target])
    # Clear the way: everything above the largest of these discs goes to the spare peg.
    hanoi(pegs, t, discs - 1, source, spare, target)
    pegs.move(source, target)
    # Bring the smaller discs back on top of it.
    hanoi(pegs, t, discs - 1, spare, target, source)
    t.exit()


def run(input: dict, t: Tracer) -> None:
    pegs = t.pegs("towers", NAMES, input["discs"])
    hanoi(pegs, t, input["discs"], 0, 2, 1)
