"""Regular expressions by Thompson's construction: compile the expression to an NFA, then follow every path at once."""

from algoviz import TracedGraph, TracedText, Tracer


class Tree:
    """A node of the expression's syntax tree."""

    def __init__(self, kind: str, at: int, left: "Tree | None" = None, right: "Tree | None" = None) -> None:
        self.kind = kind  # "char", "cat", "alt", "star", "plus" or "opt"
        self.at = at  # where its character or operator stands in the expression; -1 for "cat"
        self.left = left
        self.right = right
        self.state = -1  # the state made for it; "cat" makes none
        # The room its states take in the drawing: columns, and half rows.
        if kind == "char":
            self.width, self.height = 1, 2
        elif kind == "cat":  # side by side
            self.width, self.height = left.width + right.width, max(left.height, right.height)
        elif kind == "alt":  # the split state, then one side above the other
            self.width, self.height = 1 + max(left.width, right.width), left.height + right.height
        else:  # a repetition: the split state under the body
            self.width, self.height = left.width, left.height + 2


class Parser:
    """Reads an expression made of characters, `|`, `*`, `+`, `?` and parentheses.

    alternation = sequence { "|" sequence };  sequence = repeat { repeat };
    repeat = atom { "*" | "+" | "?" };  atom = character | "(" alternation ")".
    The expression is taken to be well formed.
    """

    def __init__(self, source: str) -> None:
        self.source = source
        self.pos = 0

    def peek(self) -> str:
        return self.source[self.pos] if self.pos < len(self.source) else ""

    def alternation(self) -> Tree:
        tree = self.sequence()
        while self.peek() == "|":
            at = self.pos
            self.pos += 1
            right = self.sequence()
            tree = Tree("alt", at, tree, right)
        return tree

    def sequence(self) -> Tree:
        tree = self.repeat()
        while self.peek() not in ("", "|", ")"):
            right = self.repeat()
            tree = Tree("cat", -1, tree, right)
        return tree

    def repeat(self) -> Tree:
        tree = self.atom()
        while self.peek() in ("*", "+", "?"):
            kind = {"*": "star", "+": "plus", "?": "opt"}[self.peek()]
            tree = Tree(kind, self.pos, tree)
            self.pos += 1
        return tree

    def atom(self) -> Tree:
        if self.peek() == "(":
            self.pos += 1
            tree = self.alternation()
            self.pos += 1  # the closing parenthesis
            return tree
        tree = Tree("char", self.pos)
        self.pos += 1
        return tree


class Fragment:
    """A piece of the machine under construction: where it starts, and its arrows that lead nowhere yet."""

    def __init__(self, start: int, exits: list[tuple[int, int]]) -> None:
        self.start = start
        self.exits = exits  # (state, 0) is the state's arrow `out`; (state, 1) is `out1`


class Nfa:
    """The machine. States are numbered from 0 in the order they are made.

    A character state reads its character and moves on along `out`. A split state reads
    nothing and moves on along both `out` and `out1`. The accepting state has no arrow.
    """

    def __init__(self, regex: TracedText, t: Tracer) -> None:
        self.regex = regex
        source = regex.to_string()
        self.label: list[str] = []  # what a state shows: its character, its operator, or "ok"
        self.reads: list[str] = []  # the character a state reads, or "" if it reads nothing
        self.out: list[int] = []
        self.out1: list[int] = []
        self.column: list[int] = []  # where the state is drawn
        self.row: list[int] = []

        tree = Parser(source).alternation()
        whole = self.build(tree, source)
        self.accept = self.add_state("ok", "", -1)
        self.patch(whole.exits, self.accept)
        self.start = whole.start

        self.place(tree, 0, 0)
        self.column[self.accept] = tree.width
        self.row[self.accept] = tree.height // 2
        self.graph: TracedGraph = t.graph("nfa", self.drawing(tree.width, tree.height))
        t.note("A letter state reads its letter and moves on; an operator state moves on without reading")
        self.seen = [-1] * len(self.label)  # the last step at which each state was reached

    def add_state(self, label: str, reads: str, at: int) -> int:
        self.label.append(label)
        self.reads.append(reads)
        self.out.append(-1)
        self.out1.append(-1)
        self.column.append(0)
        self.row.append(0)
        if at >= 0:
            self.regex.mark(at, "done")
        return len(self.label) - 1

    def patch(self, exits: list[tuple[int, int]], target: int) -> None:
        """Point every loose arrow at the target."""
        for state, which in exits:
            if which == 0:
                self.out[state] = target
            else:
                self.out1[state] = target

    def build(self, tree: Tree, source: str) -> Fragment:
        """Thompson's construction: one case for each kind of node, working upwards from the characters."""
        if tree.kind == "char":
            state = self.add_state(source[tree.at], source[tree.at], tree.at)
            tree.state = state
            return Fragment(state, [(state, 0)])
        left = self.build(tree.left, source)
        if tree.kind == "cat":  # left, then right
            right = self.build(tree.right, source)
            self.patch(left.exits, right.start)
            return Fragment(left.start, right.exits)
        if tree.kind == "alt":  # a split state chooses left or right
            right = self.build(tree.right, source)
            state = self.add_state("|", "", tree.at)
            tree.state = state
            self.out[state] = left.start
            self.out1[state] = right.start
            return Fragment(state, left.exits + right.exits)
        # The three repetitions: a split state either enters the body or leaves.
        state = self.add_state(source[tree.at], "", tree.at)
        tree.state = state
        self.out[state] = left.start
        if tree.kind == "opt":  # the body once, or not at all
            return Fragment(state, left.exits + [(state, 1)])
        self.patch(left.exits, state)  # after the body, back to the choice
        if tree.kind == "star":  # the choice comes first: the body may be skipped
            return Fragment(state, [(state, 1)])
        return Fragment(left.start, [(state, 1)])  # plus: the body comes first

    def place(self, tree: Tree, column: int, row: int) -> None:
        """Lay the states out left to right in the order the text meets them, in a box whose corner is given.

        The two sides of an alternation go above one another, and the split state of a
        repetition goes under the body it repeats.
        """
        if tree.kind == "char":
            self.column[tree.state], self.row[tree.state] = column, row + 1
        elif tree.kind == "cat":
            self.place(tree.left, column, row + (tree.height - tree.left.height) // 2)
            self.place(tree.right, column + tree.left.width, row + (tree.height - tree.right.height) // 2)
        elif tree.kind == "alt":
            self.column[tree.state], self.row[tree.state] = column, row + tree.height // 2
            self.place(tree.left, column + 1, row)
            self.place(tree.right, column + 1, row + tree.left.height)
        else:
            self.place(tree.left, column, row)
            under = column + tree.width - 1 if tree.kind == "plus" else column
            self.column[tree.state], self.row[tree.state] = under, row + tree.left.height + 1

    def drawing(self, columns: int, rows: int) -> dict:
        """The machine in the standard graph shape. A node's label is what the state reads, or its operator."""
        nodes = []
        edges = []
        for s in range(len(self.label)):
            x = 0.04 + 0.92 * self.column[s] / columns
            y = 0.5 + 0.4 * (2 * self.row[s] - rows) / max(1, rows - 2)
            nodes.append({"label": self.label[s], "x": x, "y": y})
            if self.out[s] >= 0:
                edges.append([s, self.out[s]])
            if self.out1[s] >= 0:
                edges.append([s, self.out1[s]])
        return {"directed": True, "nodes": nodes, "edges": edges}

    def reach(self, state: int, step: int, reached: list[int]) -> None:
        """Add a state to the set being gathered. A split state is passed through at once, along both arrows."""
        if self.seen[state] == step:
            return
        self.seen[state] = step
        if self.out1[state] >= 0:  # only split states have a second arrow
            self.graph.inspect(state, self.out[state])
            self.reach(self.out[state], step, reached)
            self.graph.inspect(state, self.out1[state])
            self.reach(self.out1[state], step, reached)
            return
        reached.append(state)
        self.graph.mark_node(state, "frontier")

    def matches(self, text: TracedText, t: Tracer) -> bool:
        """Does the expression match the whole text? Keeps the set of states the machine could be in."""
        current: list[int] = []
        self.reach(self.start, 0, current)
        for state in current:
            self.graph.mark_node(state, "active")
        t.set("active", len(current))
        for i in range(text.size()):
            text.pointer("i", i)
            letter = text.get(i)
            reached: list[int] = []
            for state in current:
                if self.reads[state] == letter:
                    self.graph.inspect(state, self.out[state])
                    self.reach(self.out[state], i + 1, reached)
            for state in current:
                if self.seen[state] != i + 1:
                    self.graph.mark_node(state, "idle")
            for state in reached:
                self.graph.mark_node(state, "active")
            current = reached
            t.set("active", len(current))
            if not current:
                t.note("No state is left: no text that begins like this can match")
                return False
        if self.accept in current:
            self.graph.mark_node(self.accept, "done")
            t.note("The text has been read and ok is among the states: it matches")
            return True
        t.note("The text has been read and ok is not among the states: no match")
        return False


def run(input: dict, t: Tracer) -> None:
    regex = t.text("regex", input["regex"])
    text = t.text("text", input["text"])
    text.align(regex, 0)  # one picture: the text under the expression
    nfa = Nfa(regex, t)
    nfa.matches(text, t)
