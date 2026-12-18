"""Delta debugging (the ddmin algorithm): a long input makes a program fail, and most of it has nothing
to do with the failure. Cut the input into chunks and test each chunk alone, then the input without each
chunk; keep any smaller input that still fails and start again from it. When nothing can be dropped, cut
finer, until no single element can be removed. The program is a stand-in: it fails when its input holds
certain elements in a certain order."""

from algoviz import Tracer


def fails(candidate: list[str], trigger: list[str]) -> bool:
    """Stand-in for running the program: it fails when the elements of `trigger` all occur in the
    input, in that order, with anything in between."""
    matched = 0
    for element in candidate:
        if matched < len(trigger) and element == trigger[matched]:
            matched += 1
    return matched == len(trigger)


class Reducer:
    def __init__(self, elements: list[str], trigger: list[str], t: Tracer) -> None:
        self.elements = elements
        self.trigger = trigger
        self.t = t
        self.table = t.table("tests", [], [str(i + 1) for i in range(len(elements))] + ["fails?"])
        self.verdict = len(elements)  # the column that says whether the program failed
        self.tests = 0
        self.passed: list[list[int]] = []  # the inputs already seen to pass, which need no second run
        self.smallest = -1  # the row of the smallest failing input so far

    def test(self, label: str, kept: list[int], current: list[int]) -> bool:
        """Run the program on the elements numbered in `kept`, a part of the `current` input, and add
        the test to the table. Return True if the program still fails. An input that has passed
        before is not run again."""
        if kept in self.passed:
            return False
        row = self.table.add_row(label)
        at = 0
        for i in current:
            if at < len(kept) and kept[at] == i:
                self.table.set_text(row, i, self.elements[i])
                at += 1
            else:
                self.table.mark(row, i, "rejected")
        failed = fails([self.elements[i] for i in kept], self.trigger)
        self.tests += 1
        self.t.set("tests run", self.tests)
        self.table.set_text(row, self.verdict, "yes" if failed else "no")
        self.table.mark(row, self.verdict, "target" if failed else "visited")
        if failed:
            self.smallest = row
            self.t.set("smallest failing", len(kept))
        else:
            self.passed.append(kept)
        return failed

    def ddmin(self) -> list[int]:
        """Reduce the input to elements that are all needed. Return their numbers; removing any one
        of them makes the failure go away."""
        current = list(range(len(self.elements)))
        pieces = 2  # how many chunks the input is cut into
        while len(current) >= 2:
            size = len(current)
            chunks = [current[k * size // pieces:(k + 1) * size // pieces] for k in range(pieces)]
            reduced = False
            for k in range(pieces):  # does one chunk fail alone?
                if self.test(f"only {k + 1} of {pieces}", chunks[k], current):
                    current = chunks[k]
                    pieces = 2
                    reduced = True
                    break
            if not reduced and pieces > 2:  # does the input fail without one chunk? (With two chunks that is the other chunk.)
                for k in range(pieces):
                    rest = [i for i in current if i not in chunks[k]]
                    if self.test(f"drop {k + 1} of {pieces}", rest, current):
                        current = rest
                        pieces -= 1
                        reduced = True
                        break
            if not reduced:
                if pieces >= len(current):
                    break  # every chunk is one element, and none can go
                pieces = min(2 * pieces, len(current))
        return current


def run(input: dict, t: Tracer) -> None:
    t.legend("rejected", "Left out of this test")
    t.legend("target", "Still fails: keep this input")
    t.legend("visited", "Passes: put it back")
    t.legend("done", "Smallest failing input")
    elements = input["elements"]
    reducer = Reducer(elements, input["trigger"], t)
    everything = list(range(len(elements)))
    if not reducer.test("input", everything, everything):
        t.note("The program passes on this input: there is no failure to reduce")
        return
    smallest = reducer.ddmin()
    for i in smallest:
        reducer.table.mark(reducer.smallest, i, "done")
    reducer.table.mark(reducer.smallest, reducer.verdict, "done")
    t.note(f"Reduced from {len(elements)} elements to {len(smallest)}: the program passes if any one more is "
           f"removed. That took {reducer.tests} tests")
