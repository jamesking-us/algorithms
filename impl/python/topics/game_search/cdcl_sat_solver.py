"""Conflict-driven clause learning (CDCL): a SAT solver that guesses and propagates like DPLL, but after
each conflict works out which earlier assignments caused it, records that as a new clause, and jumps
straight back to the level where the new clause forces a value. With learning switched off it is plain
chronological backtracking, for comparison."""

from algoviz import TracedGrid, Tracer


def literal_text(literal: int) -> str:
    return f"x{literal}" if literal > 0 else f"¬x{-literal}"


def clause_text(clause: list[int]) -> str:
    if not clause:
        return "the empty clause"
    return " ∨ ".join(literal_text(literal) for literal in clause)


def resolve(clause: list[int], reason: list[int], variable: int) -> list[int]:
    """The resolvent of two clauses on a variable that one has plainly and the other negated:
    every other literal of both, each once, the first clause's literals first."""
    result = [literal for literal in clause if abs(literal) != variable]
    for literal in reason:
        if abs(literal) != variable and literal not in result:
            result.append(literal)
    return result


class Solver:
    """A formula over variables x1..xn: every clause must have at least one true literal.

    A literal is a variable number, negative for "not". The trail lists the literals made true, in order;
    each has a decision level (how many guesses were in force when it was made) and, unless it was a
    guess, a reason: the clause that forced it.
    """

    def __init__(self, variables: int, clauses: list[list[int]], t: Tracer) -> None:
        self.variables = variables
        self.clauses: list[list[int]] = []
        self.names: list[str] = []  # c1, c2, ... for the formula's clauses and L1, L2, ... for learned ones
        self.t = t
        self.table: TracedGrid = t.table("clauses", [], [f"x{v}" for v in range(1, variables + 1)])
        self.shown = t.symbol_stack("trail")
        self.value = [0] * (variables + 1)  # +1 true, -1 false, 0 not yet decided
        self.level_of = [0] * (variables + 1)
        self.reason = [-1] * (variables + 1)  # the clause that forced the variable, -1 for a guess
        self.trail: list[int] = []
        self.level_start: list[int] = []  # the length of the trail when each guess was made
        self.flipped: list[bool] = []  # without learning: whether a level's guess has been tried both ways
        self.learned = 0
        self.decisions = 0
        self.conflicts = 0
        for clause in clauses:
            self.add_clause(clause, f"c{len(self.clauses) + 1}")

    def add_clause(self, clause: list[int], name: str) -> int:
        """Append a clause to the formula and to the table: +1 or -1 where a variable occurs."""
        row = self.table.add_row(f"{name}: {clause_text(clause)}")
        for literal in clause:
            self.table.set(row, abs(literal) - 1, 1 if literal > 0 else -1)
        self.clauses.append(clause)
        self.names.append(name)
        return row

    def level(self) -> int:
        return len(self.level_start)

    def literal_value(self, literal: int) -> int:
        """+1 if the literal is true, -1 if it is false, 0 if its variable is undecided."""
        value = self.value[abs(literal)]
        return value if literal > 0 else -value

    def assign(self, literal: int, reason: int) -> None:
        """Make a literal true at the current level: a guess (reason -1), or forced by a clause."""
        v = abs(literal)
        self.value[v] = 1 if literal > 0 else -1
        self.level_of[v] = self.level()
        self.reason[v] = reason
        self.trail.append(literal)
        why = "guess" if reason == -1 else self.names[reason]
        self.shown.push(f"{literal_text(literal)} @{self.level()} {why}")
        for c, clause in enumerate(self.clauses):
            if literal in clause:
                self.table.mark(c, v - 1, "done")
            elif -literal in clause:
                self.table.mark(c, v - 1, "visited")

    def undo_to(self, length: int) -> None:
        """Take back every assignment made since the trail was `length` long."""
        while len(self.trail) > length:
            literal = self.trail.pop()
            v = abs(literal)
            self.shown.pop()
            self.value[v] = 0
            for c, clause in enumerate(self.clauses):
                if literal in clause or -literal in clause:
                    self.table.mark(c, v - 1, "idle")

    def jump_back(self, level: int) -> None:
        """Drop every decision level above `level`."""
        if level < self.level():
            self.undo_to(self.level_start[level])
            del self.level_start[level:]
            del self.flipped[level:]
        self.t.set("level", self.level())

    def propagate(self) -> int:
        """Make every forced assignment. Returns the number of a clause with every literal false, or -1."""
        changed = True
        while changed:
            changed = False
            for c, clause in enumerate(self.clauses):
                if any(self.literal_value(literal) > 0 for literal in clause):
                    continue
                left = [literal for literal in clause if self.literal_value(literal) == 0]
                if not left:
                    return c
                if len(left) == 1:
                    # A unit clause: its last literal must be true, and the clause is the reason.
                    self.assign(left[0], c)
                    changed = True
        return -1

    def decide(self) -> bool:
        """Guess true for the lowest-numbered undecided variable. False if every clause is already satisfied."""
        if all(any(self.literal_value(literal) > 0 for literal in clause) for clause in self.clauses):
            return False
        v = 1
        while self.value[v] != 0:
            v += 1
        self.level_start.append(len(self.trail))
        self.flipped.append(False)
        self.decisions += 1
        self.t.set("decisions", self.decisions)
        self.t.set("level", self.level())
        self.assign(v, -1)
        return True

    def analyse(self, conflict: int) -> list[int]:
        """Work back from a conflict to a clause that the formula implies and that rules it out.

        Start from the clause with every literal false. While it has more than one literal from the
        current level, resolve it with the reason of the one assigned last. What is left has a single
        literal from the current level: the first unique implication point. At level 0 nothing was
        guessed, so the resolving goes on until no literal is left at all.
        """
        t = self.t
        clause = list(self.clauses[conflict])
        t.set("resolvent", clause_text(clause))
        position = len(self.trail) - 1
        keep = 1 if self.level() > 0 else 0
        while sum(1 for literal in clause if self.level_of[abs(literal)] == self.level()) > keep:
            while -self.trail[position] not in clause:
                position -= 1
            v = abs(self.trail[position])
            because = self.reason[v]
            self.table.mark(because, v - 1, "active")
            clause = resolve(clause, self.clauses[because], v)
            t.note(f"{literal_text(self.trail[position])} was forced by {self.names[because]}: "
                   f"resolving on x{v} leaves {clause_text(clause)}")
            t.set("resolvent", clause_text(clause))
            self.table.mark(because, v - 1, "done")
        return clause

    def learn(self, clause: list[int]) -> None:
        """Add a learned clause, jump back to the deepest level of its other literals, and make its
        one literal from the conflict level true: the clause now forces it."""
        asserting = 0
        back = 0
        for literal in clause:
            if self.level_of[abs(literal)] == self.level():
                asserting = literal
            elif self.level_of[abs(literal)] > back:
                back = self.level_of[abs(literal)]
        self.learned += 1
        self.t.note(f"Learn L{self.learned}: {clause_text(clause)}. Jump back to level {back}, "
                    f"where it forces {literal_text(asserting)}")
        self.jump_back(back)
        row = self.add_clause(clause, f"L{self.learned}")
        for literal in clause:
            if literal != asserting:
                self.table.mark(row, abs(literal) - 1, "visited")
        self.t.set("resolvent", None)
        self.assign(asserting, row)

    def backtrack(self) -> bool:
        """Without learning: return to the most recent guess not yet tried both ways and flip it.
        False if there is none left."""
        while self.level() > 0 and self.flipped[-1]:
            self.jump_back(self.level() - 1)
        if self.level() == 0:
            return False
        guess = self.trail[self.level_start[-1]]
        self.t.note(f"Take back the latest guess not yet tried both ways, x{abs(guess)}, and try it false")
        self.undo_to(self.level_start[-1])
        self.flipped[-1] = True
        self.t.set("level", self.level())
        self.assign(-guess, -1)
        return True

    def solve(self, learning: bool) -> bool:
        """Propagate, guess, and on every conflict either learn a clause and jump back, or backtrack."""
        self.t.set("level", 0)
        while True:
            conflict = self.propagate()
            if conflict == -1:
                if not self.decide():
                    return True
                continue
            self.conflicts += 1
            self.t.set("conflicts", self.conflicts)
            for literal in self.clauses[conflict]:
                self.table.mark(conflict, abs(literal) - 1, "target")
            self.t.note(f"Conflict: every literal of {self.names[conflict]} is false")
            if learning:
                clause = self.analyse(conflict)
            for literal in self.clauses[conflict]:
                self.table.mark(conflict, abs(literal) - 1, "visited")
            if not learning:
                if not self.backtrack():
                    return False
            elif not clause:
                return False
            else:
                self.learn(clause)


def tally(solver: Solver) -> str:
    guesses = "1 guess" if solver.decisions == 1 else f"{solver.decisions} guesses"
    clashes = "1 conflict" if solver.conflicts == 1 else f"{solver.conflicts} conflicts"
    return f"{guesses}, {clashes}"


def satisfiable(variables: int, clauses: list[list[int]], learning: bool, t: Tracer) -> tuple[list[int] | None, Solver]:
    """A satisfying assignment (+1 true, -1 false, 0 either, for x1..xn) or None, and the solver that found it."""
    t.legend("done", "True")
    t.legend("visited", "False")
    t.legend("target", "Conflict")
    t.legend("active", "Resolved on")
    solver = Solver(variables, clauses, t)
    if solver.solve(learning):
        t.note(f"Satisfiable: every clause has a true literal ({tally(solver)})")
        return solver.value[1:], solver
    if learning:
        t.note(f"Resolving reached the empty clause, which nothing satisfies: unsatisfiable ({tally(solver)})")
    else:
        t.note(f"Unsatisfiable: every guess has failed both ways ({tally(solver)})")
    return None, solver


def run(input: dict, t: Tracer) -> None:
    satisfiable(input["variables"], input["clauses"], input["learning"], t)
