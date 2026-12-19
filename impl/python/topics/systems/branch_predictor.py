"""Branch predictors: guess whether each conditional branch will be taken before it is known, and count
the wrong guesses. Four predictors see the same branches: always-taken; one bit per table entry (what
the branch did last time); a two-bit saturating counter per entry (which takes two surprises to change
its mind); and two-bit counters indexed by the last two outcomes of all branches (global history)."""

from algoviz import Prng, TracedGrid, Tracer

SLOTS = 4  # entries in a table: a branch at address pc uses entry pc mod 4, and two history bits make 4 patterns
ALWAYS, ONE_BIT, TWO_BIT, HISTORY = range(4)  # rows of the predictors table
NAMES = ["always taken", "one-bit", "two-bit", "history"]
MISSES = SLOTS  # the column of wrong guesses


def branch_trace(branches: list[dict], rounds: int, prng: Prng) -> list[tuple[int, bool]]:
    """The branches a small program executes, as (address, taken) pairs. Each round every branch runs
    once, in order. A branch with a pattern such as "TTTN" (a loop of four trips) repeats it for ever;
    a branch with a percentage is taken at random that often."""
    trace = []
    for r in range(rounds):
        for branch in branches:
            if "pattern" in branch:
                pattern = branch["pattern"]
                taken = pattern[r % len(pattern)] == "T"
            else:
                taken = prng.next_int(100) < branch["percent"]
            trace.append((branch["pc"], taken))
    return trace


def counted(counter: int, taken: bool) -> int:
    """A two-bit saturating counter after one more outcome: up for taken, down for not, staying within 0 to 3."""
    if taken:
        return counter + 1 if counter < 3 else 3
    return counter - 1 if counter > 0 else 0


class Predictors:
    def __init__(self, table: TracedGrid) -> None:
        self.table = table
        self.history = 0  # the last two outcomes as a number: older outcome in the high bit, taken = 1
        self.misses = [0, 0, 0, 0]
        for slot in range(SLOTS):
            table.set(ONE_BIT, slot, 0)  # "not taken last time"
            table.set(TWO_BIT, slot, 1)  # weakly not taken
            table.set(HISTORY, slot, 1)
        for row in range(4):
            table.set(row, MISSES, 0)

    def branch(self, pc: int, taken: bool) -> list[bool]:
        """Every predictor guesses the branch at `pc`, then learns the outcome. Returns the four guesses."""
        table = self.table
        slot = pc % SLOTS
        last = table.get(ONE_BIT, slot)
        counter = table.get(TWO_BIT, slot)
        by_history = table.get(HISTORY, self.history)
        guesses = [True, last == 1, counter >= 2, by_history >= 2]
        for row in range(4):
            if guesses[row] != taken:
                self.misses[row] += 1
                table.set(row, MISSES, self.misses[row])
        if (last == 1) != taken:
            table.set(ONE_BIT, slot, 1 if taken else 0)
        if counted(counter, taken) != counter:
            table.set(TWO_BIT, slot, counted(counter, taken))
        if counted(by_history, taken) != by_history:
            table.set(HISTORY, self.history, counted(by_history, taken))
        self.history = (self.history * 2 + (1 if taken else 0)) % SLOTS
        return guesses


def run(input: dict, t: Tracer) -> None:
    trace = branch_trace(input["branches"], input["rounds"], Prng(input["seed"]))
    outcomes = t.text("outcomes", "".join("T" if taken else "N" for _, taken in trace))
    table = t.table("predictors", NAMES, ["0 / NN", "1 / NT", "2 / TN", "3 / TT", "misses"])
    chart = t.plot("accuracy", NAMES, "branches seen", "percent right")
    predictors = Predictors(table)
    shown = -1
    for i, (pc, taken) in enumerate(trace):
        outcomes.pointer("now", i)
        if pc != shown:
            shown = pc
            t.set("branch", f"address {pc}, entry {pc % SLOTS}")
        predictors.branch(pc, taken)
        for row in range(4):
            chart.add(NAMES[row], i + 1, 100.0 * (i + 1 - predictors.misses[row]) / (i + 1))
    outcomes.pointer("now", -1)
    wrong = ", ".join(f"{NAMES[row]} {predictors.misses[row]}" for row in range(4))
    t.note(f"Wrong guesses out of {len(trace)}: {wrong}")
