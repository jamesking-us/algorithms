"""Program synthesis by example: find an expression that maps every example input to its wanted output
by enumerating expressions from the smallest up. Each new expression is built from two already kept
and is judged by its outputs on the examples; one that behaves like an expression already kept is
dropped, so that only one representative of each behaviour is ever built upon."""

from algoviz import TracedGrid, Tracer


def apply(op: str, a: int, b: int) -> int:
    if op == "+":
        return a + b
    if op == "-":
        return a - b
    if op == "*":
        return a * b
    if op == "max":
        return a if a > b else b
    raise ValueError(f"unknown operator: {op}")


class Expression:
    """An input, a constant, or an operator applied to two smaller expressions of the bank."""

    def __init__(self, text: str, size: int, values: list[int], op: str = "", left: int = -1, right: int = -1,
                 argument: int = -1, constant: int = 0) -> None:
        self.text = text
        self.size = size  # the number of inputs, constants and operators in it
        self.values = values  # its output on each example: its behaviour
        self.op = op
        self.left, self.right = left, right  # positions in the bank
        self.argument = argument  # which input it is, if it is one
        self.constant = constant
        self.row = -1  # its row in the table, if it is shown


class Synthesiser:
    def __init__(self, input: dict, t: Tracer) -> None:
        self.t = t
        self.names: list[str] = input["inputs"]
        self.constants: list[int] = input["constants"]
        self.operators: list[str] = input["operators"]
        self.examples: list[dict] = input["examples"]
        self.wanted = [example["want"] for example in self.examples]
        self.prune: bool = input["prune"]
        self.detail_size: int = input["detail_size"]
        self.max_candidates: int = input["max_candidates"]
        self.capped = False
        self.bank: list[Expression] = []
        self.sized: list[list[int]] = []  # sized[s] lists the bank positions of the expressions of size s
        self.tried = 0
        labels = [self.label(example["args"]) for example in self.examples]
        self.table: TracedGrid = t.table("bank", [], labels)
        self.sizes: TracedGrid = t.table("sizes", [], ["tried", "kept"])
        row = self.table.add_row("wanted")
        for k, value in enumerate(self.wanted):
            self.table.set(row, k, value)
            self.table.mark(row, k, "target")

    def label(self, args: list[int]) -> str:
        return ", ".join(f"{name}={args[k]}" for k, name in enumerate(self.names))

    def bracketed(self, e: Expression) -> str:
        return e.text if e.size == 1 or e.op == "max" else f"({e.text})"

    def combine(self, op: str, left: int, right: int) -> Expression:
        a, b = self.bank[left], self.bank[right]
        values = [apply(op, a.values[k], b.values[k]) for k in range(len(self.examples))]
        if op == "max":
            text = f"max({a.text}, {b.text})"
        else:
            text = f"{self.bracketed(a)} {op} {self.bracketed(b)}"
        return Expression(text, a.size + b.size + 1, values, op, left, right)

    def twin(self, values: list[int]) -> int:
        """The position of a kept expression with exactly these outputs, or -1."""
        for position, kept in enumerate(self.bank):
            if kept.values == values:
                return position
        return -1

    def show(self, e: Expression) -> None:
        """Give an expression a row in the table: its output on each example."""
        e.row = self.table.add_row(e.text)
        for k, value in enumerate(e.values):
            self.table.set(e.row, k, value)
            if value == self.wanted[k]:
                self.table.mark(e.row, k, "done")

    def consider(self, e: Expression, detailed: bool) -> bool:
        """Judge one candidate by its behaviour: drop it if a kept expression already behaves the same,
        otherwise keep it. Returns whether it is the program wanted."""
        self.tried += 1
        same = self.twin(e.values) if self.prune else -1
        if same != -1:
            if detailed:
                self.t.set("candidate", f"{e.text} behaves like {self.bank[same].text}: dropped")
                if self.bank[same].row != -1:
                    self.table.get(self.bank[same].row, 0)
            return False
        self.bank.append(e)
        self.sized[e.size].append(len(self.bank) - 1)
        if detailed:
            self.t.set("candidate", f"{e.text}: kept")
            self.show(e)
        return e.values == self.wanted

    def grow(self, size: int, detailed: bool) -> bool:
        """Build and judge every candidate of one size, in a fixed order, stopping at the program wanted
        (returns True) or at the limit on candidates (sets `capped`)."""
        if size == 1:
            for k, name in enumerate(self.names):
                values = [example["args"][k] for example in self.examples]
                if self.consider(Expression(name, 1, values, argument=k), detailed):
                    return True
            for constant in self.constants:
                values = [constant] * len(self.examples)
                if self.consider(Expression(str(constant), 1, values, constant=constant), detailed):
                    return True
            return False
        for left_size in range(1, size - 1, 2):  # the sizes of the two parts add up to one less
            for left in self.sized[left_size]:
                for right in self.sized[size - 1 - left_size]:
                    for op in self.operators:
                        if self.tried == self.max_candidates:
                            self.capped = True
                            return False
                        if self.consider(self.combine(op, left, right), detailed):
                            return True
        return False

    def search(self, max_size: int) -> int:
        """Grow expressions by size until one produces every wanted output. Returns its position in the
        bank, or -1 if the size limit or the limit on candidates is reached first."""
        t = self.t
        self.sized = [[] for _ in range(max_size + 1)]
        for size in range(1, max_size + 1, 2):  # a binary operator joins two odd sizes into an odd size
            row = self.sizes.add_row(f"size {size}")
            tried_before, kept_before = self.tried, len(self.bank)
            found = self.grow(size, size <= self.detail_size)
            self.sizes.set(row, 0, self.tried - tried_before)
            self.sizes.set(row, 1, len(self.bank) - kept_before)
            t.set("tried", self.tried)
            t.set("kept", len(self.bank))
            if found:
                return len(self.bank) - 1
            if self.capped:
                t.note(f"Stopped at the limit of {self.tried} candidates, part of the way through size {size}")
                return -1
            if size == self.detail_size and size < max_size:
                t.note("Larger sizes are built the same way: from here on only their counts are shown")
        t.note(f"No expression of size {max_size} or less fits the examples")
        return -1

    def value(self, position: int, args: list[int]) -> int:
        """Run a kept expression on inputs it was not built from."""
        e = self.bank[position]
        if e.argument != -1:
            return args[e.argument]
        if e.op == "":
            return e.constant
        return apply(e.op, self.value(e.left, args), self.value(e.right, args))


def synthesise(input: dict, t: Tracer) -> tuple[Synthesiser, int]:
    """Search for a program, then run it on the held-out examples. Returns the search and the bank
    position of the program found, or -1."""
    t.legend("target", "Wanted")
    t.legend("done", "Matches")
    t.legend("path", "Found")
    t.legend("frontier", "Wrong")
    search = Synthesiser(input, t)
    held_out = input["held_out"]
    labels = [search.label(example["args"]) for example in search.examples]
    labels += [f"held out: {search.label(example['args'])}" for example in held_out]
    check = t.table("examples", labels, ["want", "got"])
    for k, example in enumerate(search.examples + held_out):
        check.set(k, 0, example["want"])
    found = search.search(input["max_size"])
    t.set("candidate", None)
    if found == -1:
        return search, found
    program = search.bank[found]
    if program.row == -1:
        search.show(program)
    for k in range(len(search.examples)):
        search.table.mark(program.row, k, "path")
    t.note(f"{program.text} gives the wanted output on every example, and nothing smaller does")
    wrong = 0
    for k, example in enumerate(search.examples + held_out):
        got = search.value(found, example["args"])
        check.set(k, 1, got)
        check.mark(k, 1, "done" if got == example["want"] else "frontier")
        if got != example["want"]:
            wrong += 1
    if wrong > 0:
        t.note(f"But it is wrong on {wrong} of the {len(held_out)} held-out examples: "
               "it fits what it was shown, and that was not enough to pin the intended program down")
    elif held_out:
        t.note(f"It is right on the {len(held_out)} held-out examples as well")
    return search, found


def run(input: dict, t: Tracer) -> None:
    synthesise(input, t)
