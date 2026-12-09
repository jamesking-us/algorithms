"""DPLL: decide whether a formula in conjunctive normal form can be made true, by guessing and propagating."""

from algoviz import TracedStack, Tracer


def literal_text(literal: int) -> str:
    return f"x{literal}" if literal > 0 else f"¬x{-literal}"


def clause_text(clause: list[int]) -> str:
    return " ∨ ".join(literal_text(literal) for literal in clause)


class Dpll:
    """A formula over variables x1..xn: every clause must have at least one true literal.

    A literal is a variable number, negative for "not". The table has a row for every clause and
    a column for every variable, holding +1 or -1 where the variable occurs.
    """

    def __init__(self, variables: int, clauses: list[list[int]], t: Tracer) -> None:
        self.variables = variables
        self.clauses = clauses
        self.t = t
        names = [f"x{v}" for v in range(1, variables + 1)]
        signs = [[None] * variables for _ in clauses]
        self.occurs: list[list[int]] = [[] for _ in range(variables + 1)]  # the clauses each variable is in
        for c, clause in enumerate(clauses):
            for literal in clause:
                signs[c][abs(literal) - 1] = 1 if literal > 0 else -1
                self.occurs[abs(literal)].append(c)
        self.table = t.grid("clauses", {"values": signs, "row_labels": [clause_text(c) for c in clauses], "col_labels": names})
        self.assignment = t.table("assignment", ["value"], names)
        self.trail: TracedStack = t.stack("trail")
        self.value = [0] * (variables + 1)  # +1 true, -1 false, 0 not yet decided
        self.decisions = 0
        self.conflicts = 0

    def literal_value(self, literal: int) -> int:
        """+1 if the literal is true, -1 if it is false, 0 if its variable is undecided."""
        value = self.value[abs(literal)]
        return value if literal > 0 else -value

    def assign(self, literal: int, decision: bool) -> None:
        """Make a literal true: a guess, or forced by the clauses."""
        v = abs(literal)
        self.value[v] = 1 if literal > 0 else -1
        self.trail.push(literal)
        self.assignment.set(0, v - 1, 1 if literal > 0 else 0)
        self.assignment.mark(0, v - 1, "pivot" if decision else "path")
        for c in self.occurs[v]:
            self.table.mark(c, v - 1, "done" if self.literal_value(self.sign_in(c, v)) > 0 else "rejected")

    def sign_in(self, c: int, v: int) -> int:
        """The literal of variable v in clause c."""
        for literal in self.clauses[c]:
            if abs(literal) == v:
                return literal
        return 0

    def undo(self, depth: int) -> None:
        """Take back every assignment made since the trail was `depth` long."""
        while self.trail.size() > depth:
            v = abs(self.trail.pop())
            self.value[v] = 0
            self.assignment.clear(0, v - 1)
            self.assignment.mark(0, v - 1, "idle")
            for c in self.occurs[v]:
                self.table.mark(c, v - 1, "idle")

    def satisfied(self, c: int) -> bool:
        return any(self.literal_value(literal) > 0 for literal in self.clauses[c])

    def open_literals(self, c: int) -> list[int]:
        """The literals of a clause whose variables are undecided."""
        return [literal for literal in self.clauses[c] if self.literal_value(literal) == 0]

    def propagate(self) -> bool:
        """Make every forced assignment. Returns False if some clause can no longer be satisfied."""
        while True:
            forced = False
            for c in range(len(self.clauses)):
                if self.satisfied(c):
                    continue
                left = self.open_literals(c)
                if not left:
                    self.conflicts += 1
                    self.t.set("conflicts", self.conflicts)
                    self.t.note(f"Every literal of {clause_text(self.clauses[c])} is false: a conflict")
                    return False
                if len(left) == 1:
                    # A unit clause: its last literal must be true.
                    self.table.mark(c, abs(left[0]) - 1, "active")
                    self.t.note(f"Only {literal_text(left[0])} is left in {clause_text(self.clauses[c])}: it must be true")
                    self.assign(left[0], False)
                    forced = True
                    break
            if forced:
                continue
            # A pure literal: a variable that occurs with only one sign in the clauses still open.
            for v in range(1, self.variables + 1):
                if self.value[v] != 0:
                    continue
                signs = 0  # bit 1: occurs positive, bit 2: occurs negative
                for c in self.occurs[v]:
                    if not self.satisfied(c):
                        signs |= 1 if self.sign_in(c, v) > 0 else 2
                if signs == 1 or signs == 2:
                    literal = v if signs == 1 else -v
                    self.t.note(f"x{v} occurs only as {literal_text(literal)} in the open clauses: make it true")
                    self.assign(literal, False)
                    forced = True
                    break
            if not forced:
                return True

    def solve(self) -> bool:
        """Propagate, then guess a variable both ways in turn, backtracking from conflicts."""
        if not self.propagate():
            return False
        undecided = 0
        for c in range(len(self.clauses)):
            if not self.satisfied(c):
                undecided = abs(self.open_literals(c)[0])  # a variable of the first open clause
                break
        if undecided == 0:
            return True  # every clause is satisfied
        for literal in (undecided, -undecided):
            depth = self.trail.size()
            self.decisions += 1
            self.t.set("decisions", self.decisions)
            self.t.note(f"Guess x{undecided} = {'true' if literal > 0 else 'false'}")
            self.assign(literal, True)
            if self.solve():
                return True
            self.undo(depth)
        return False


def tally(decisions: int, conflicts: int) -> str:
    guesses = "1 guess" if decisions == 1 else f"{decisions} guesses"
    clashes = "1 conflict" if conflicts == 1 else f"{conflicts} conflicts"
    return f"{guesses}, {clashes}"


def satisfiable(variables: int, clauses: list[list[int]], t: Tracer) -> list[int] | None:
    """A satisfying assignment (+1 true, -1 false, 0 either, for x1..xn), or None if there is none."""
    t.legend("pivot", "Guess")
    t.legend("path", "Forced")
    t.legend("done", "True")
    t.legend("rejected", "False")
    dpll = Dpll(variables, clauses, t)
    if not dpll.solve():
        t.note(f"Unsatisfiable: every guess ends in a conflict ({tally(dpll.decisions, dpll.conflicts)})")
        return None
    t.note(f"Satisfiable: every clause has a true literal ({tally(dpll.decisions, dpll.conflicts)})")
    return dpll.value[1:]


def run(input: dict, t: Tracer) -> None:
    satisfiable(input["variables"], input["clauses"], t)
