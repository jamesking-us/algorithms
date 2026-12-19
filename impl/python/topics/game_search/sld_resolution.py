"""Prolog-style resolution (SLD): answer a query against facts and rules by taking the first goal, trying
each clause whose head unifies with it in the order written, replacing the goal by that clause's body,
and going back to the most recent untried clause whenever a goal cannot be resolved."""

from algoviz import Tracer

Atom = list[str]  # a predicate name followed by its arguments, each a constant or a variable


def is_variable(term: str) -> bool:
    """Variables start with a capital letter, as in Prolog; anything else is a constant."""
    return "A" <= term[0] <= "Z"


def atom_text(atom: Atom) -> str:
    return f"{atom[0]}({', '.join(atom[1:])})"


def clause_text(clause: list[Atom]) -> str:
    if len(clause) == 1:
        return f"{atom_text(clause[0])}."
    return f"{atom_text(clause[0])} :- {', '.join(atom_text(atom) for atom in clause[1:])}."


class Resolution:
    """A program, a substitution built up by unification, and the trail that lets it be undone."""

    def __init__(self, program: list[list[Atom]], query: list[Atom], depth_limit: int, step_limit: int, t: Tracer) -> None:
        self.program = program
        self.depth_limit = depth_limit
        self.step_limit = step_limit
        self.t = t
        self.binding: dict[str, str] = {}  # what each bound variable stands for
        self.bound: list[str] = []  # the variables bound so far, in order, so that binding can be undone
        self.steps = 0  # clause heads tried against a goal
        self.stopped = ""  # why the search was cut short, if it was
        self.answers: list[list[str]] = []
        self.variables: list[str] = []
        for atom in query:
            for term in atom[1:]:
                if is_variable(term) and term not in self.variables:
                    self.variables.append(term)
        self.uses = [0] * len(program)
        self.clauses = t.table("program", [f"{k + 1}: {clause_text(clause)}" for k, clause in enumerate(program)], ["used"])
        self.pending = t.symbol_stack("goals")  # the goals still to prove, the next one on top
        self.trail = t.symbol_stack("bindings")
        self.found = t.table("answers", [], self.variables if self.variables else ["proved"])

    def walk(self, term: str) -> str:
        """Follow the substitution from a variable to what it stands for now."""
        while term in self.binding:
            term = self.binding[term]
        return term

    def resolved(self, atom: Atom) -> Atom:
        """An atom with the substitution applied to its arguments."""
        return [atom[0]] + [self.walk(term) for term in atom[1:]]

    def bind(self, variable: str, term: str) -> None:
        self.binding[variable] = term
        self.bound.append(variable)
        self.trail.push(f"{variable} = {term}")

    def undo(self, length: int) -> None:
        """Forget every binding made since `length` variables were bound."""
        while len(self.bound) > length:
            del self.binding[self.bound.pop()]
            self.trail.pop()

    def unify(self, goal: Atom, head: Atom) -> bool:
        """Make a goal and a clause head equal by binding variables, if that is possible.
        Bindings made before a mismatch is found are left for the caller to undo."""
        if goal[0] != head[0] or len(goal) != len(head):
            return False
        for k in range(1, len(goal)):
            a = self.walk(goal[k])
            b = self.walk(head[k])
            if a == b:
                continue
            if is_variable(b):
                self.bind(b, a)
            elif is_variable(a):
                self.bind(a, b)
            else:
                return False  # two different constants
        return True

    def renamed(self, clause: list[Atom], depth: int) -> list[Atom]:
        """A copy of a clause with variables of its own: X becomes X1 at the first step of a derivation,
        X2 at the second, and so on. No two steps of one derivation share a depth, so none share a name."""
        return [[atom[0]] + [f"{term}{depth}" if is_variable(term) else term for term in atom[1:]] for atom in clause]

    def record_answer(self) -> None:
        values = [self.walk(variable) for variable in self.variables]
        self.answers.append(values)
        row = self.found.add_row(f"answer {len(self.answers)}")
        if not self.variables:
            self.found.set_text(row, 0, "yes")
            self.t.note("Nothing is left to prove: the query holds. Go back for other proofs")
            return
        for k, value in enumerate(values):
            self.found.set_text(row, k, value)
        shown = ", ".join(f"{variable} = {values[k]}" for k, variable in enumerate(self.variables))
        self.t.note(f"Nothing is left to prove: {shown}. Go back for more answers")

    def solve(self, goals: list[Atom], depth: int) -> None:
        """Prove the goals in order, depth first, recording an answer each time none are left.
        The stack on screen holds the same goals, the first of them on top."""
        if not goals:
            self.record_answer()
            return
        goal = self.resolved(goals[0])
        self.pending.pop()
        self.t.set("goal", atom_text(goal))
        if depth > self.depth_limit:
            self.stopped = (f"Stopped {depth} goals deep: {goal[0]} keeps calling itself with nothing new known. "
                            "Prolog would go on until it ran out of memory")
            return
        for k, clause in enumerate(self.program):
            if clause[0][0] != goal[0] or len(clause[0]) != len(goal):
                continue  # another predicate: Prolog's index never looks at it
            if self.steps >= self.step_limit:
                self.stopped = f"Stopped after {self.steps} resolution steps"
                return
            self.steps += 1
            fresh = self.renamed(clause, depth)
            mark = len(self.bound)
            self.clauses.get(k, 0)
            if self.unify(goal, fresh[0]):
                self.uses[k] += 1
                self.clauses.set(k, 0, self.uses[k])
                # The goal is replaced by the clause's body, with what is known so far filled in.
                body = [self.resolved(atom) for atom in fresh[1:]]
                for at in range(len(body) - 1, -1, -1):
                    self.pending.push(atom_text(body[at]))
                self.solve(body + goals[1:], depth + 1)
                if self.stopped != "":
                    return
                # Back here for another way to prove the goal: take the body off again.
                for _ in body:
                    self.pending.pop()
                self.t.set("goal", atom_text(goal))
            self.undo(mark)
        # No clause is left for this goal: put it back and fail back to the choice made before it.
        self.t.note(f"No clause is left for {atom_text(goal)}: go back to the choice before it")
        self.pending.push(atom_text(goals[0]))


def answer(input: dict, t: Tracer) -> Resolution:
    """Run a query and return the finished search: its answers and whether it was cut short."""
    query = input["query"]
    search = Resolution(input["program"], query, input["depth_limit"], input["step_limit"], t)
    t.note(f"Query: {', '.join(atom_text(atom) for atom in query)}?")
    for at in range(len(query) - 1, -1, -1):
        search.pending.push(atom_text(query[at]))
    search.solve(query, 1)
    if search.stopped == "":
        t.set("goal", None)
    t.set("steps", search.steps)
    if search.stopped != "":
        t.note(search.stopped)
    elif not search.answers:
        t.note("Every clause has been tried and none led to a proof: the answer is no")
    else:
        count = len(search.answers)
        t.note(f"No clause is left to try: {count} {'answer' if count == 1 else 'answers'} in all")
    return search


def run(input: dict, t: Tracer) -> None:
    answer(input, t)
