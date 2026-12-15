"""Property-based testing and shrinking: instead of hand-picked examples, state a property that must
hold for every input, generate random inputs until one breaks it, then shrink that input: try smaller
variants (drop an element, halve a number) and keep any that still fails, until no variant does. What is
left is a small counterexample that shows the bug with nothing else in the way."""

from algoviz import Prng, Tracer


def largest_skipping_last(xs: list[int]) -> int:
    """Meant to return the largest element. The loop stops one short, so it never looks at the last."""
    best = xs[0]
    for i in range(1, len(xs) - 1):
        best = max(best, xs[i])
    return best


def sum_of_first_three(xs: list[int]) -> int:
    """Meant to return the sum. It copies the list into a buffer with room for three numbers first, so
    anything after the third is left out."""
    buffer = xs[:3]
    total = 0
    for x in buffer:
        total += x
    return total


def sort_dropping_repeats(xs: list[int]) -> list[int]:
    """Meant to sort. It builds the answer by inserting each new value in place, and skips a value it
    has already placed, so repeated values are lost."""
    out: list[int] = []
    for x in xs:
        at = 0
        while at < len(out) and out[at] < x:
            at += 1
        if at == len(out) or out[at] != x:
            out.insert(at, x)
    return out


def holds(function: str, xs: list[int]) -> bool:
    """The property of each function under test. True if it holds for this input."""
    if function == "largest":
        result = largest_skipping_last(xs)
        return all(result >= x for x in xs)  # the largest is at least every element
    if function == "sum":
        return sum_of_first_three(xs) == sum_of_first_three(xs[::-1])  # a sum does not depend on the order
    return len(sort_dropping_repeats(xs)) == len(xs)  # sorting keeps every element


class Search:
    def __init__(self, function: str, width: int, t: Tracer) -> None:
        self.function = function
        self.t = t
        self.table = t.table("candidates", [], [str(c) for c in range(width)] + ["holds?"])
        self.verdict = width  # the column that says whether the property held
        self.tried = 0
        self.last_failing = -1  # the row of the latest candidate that failed

    def fails(self, label: str, xs: list[int]) -> bool:
        """Run the property on a candidate and add it to the table. Return True if the property FAILS."""
        self.tried += 1
        row = self.table.add_row(label)
        for c, x in enumerate(xs):
            self.table.set(row, c, x)
        ok = holds(self.function, xs)
        self.table.set_text(row, self.verdict, "yes" if ok else "no")
        self.table.mark(row, self.verdict, "visited" if ok else "target")
        if not ok:
            self.last_failing = row
        return not ok

    def generate(self, tests: int, max_length: int, max_value: int, prng: Prng) -> list[int] | None:
        """Try random lists until one breaks the property. Return it, or None if `tests` lists all pass."""
        for test in range(1, tests + 1):
            length = 1 + prng.next_int(max_length)
            xs = [prng.next_int(max_value + 1) for _ in range(length)]
            if self.fails(f"test {test}", xs):
                return xs
        return None

    def shrink(self, xs: list[int]) -> list[int]:
        """Make a failing input smaller, one accepted step at a time, until no step keeps it failing."""
        step = 0
        improved = True
        while improved:
            improved = False
            i = 0
            while i < len(xs) and len(xs) > 1:  # first try leaving each element out
                step += 1
                candidate = xs[:i] + xs[i + 1:]
                if self.fails(f"drop {step}", candidate):
                    xs = candidate
                    improved = True
                    self.t.set("smallest failing", str(xs))
                else:
                    i += 1
            for i in range(len(xs)):  # then try halving each number, for as long as that keeps failing
                while xs[i] > 0:
                    step += 1
                    candidate = xs[:i] + [xs[i] // 2] + xs[i + 1:]
                    if not self.fails(f"halve {step}", candidate):
                        break
                    xs = candidate
                    improved = True
                    self.t.set("smallest failing", str(xs))
        return xs


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Fails: kept")
    t.legend("visited", "Holds: discarded")
    t.legend("done", "Smallest found")
    search = Search(input["function"], input["max_length"], t)
    failing = search.generate(input["tests"], input["max_length"], input["max_value"], Prng(input["seed"]))
    if failing is None:
        t.note(f"All {input['tests']} random lists satisfy the property. That is no proof: "
               "the generator may never produce the input that breaks it")
        return
    t.set("smallest failing", str(failing))
    t.note(f"Test {search.tried} breaks the property with {failing}. Now shrink it: "
           "keep any smaller list that still fails")
    smallest = search.shrink(failing)
    search.table.mark(search.last_failing, search.verdict, "done")
    t.note(f"No smaller variant of {smallest} fails: it is the counterexample to report, "
           f"after {search.tried} lists tried")
