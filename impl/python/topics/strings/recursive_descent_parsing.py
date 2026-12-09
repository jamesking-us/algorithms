"""Recursive descent: one function per rule of the grammar, each calling the others, build the parse tree of an expression."""

from algoviz import TracedNode, TracedText, Tracer


class ParseError(Exception):
    """The input does not follow the grammar."""


class Parser:
    """Parses and evaluates expressions of single digits, +, -, * and parentheses.

    expr   = term { ("+" | "-") term }
    term   = factor { "*" factor }
    factor = digit | "(" expr ")"

    Each rule is a method. A call of a method adds a node for its rule under the node of the
    rule that called it, so the tree grows as the calls go deeper.
    """

    def __init__(self, text: TracedText, t: Tracer) -> None:
        self.text = text
        self.t = t
        self.pos = 0
        self.tree = t.nodes("parse tree", "tree")
        self.pending: list[TracedNode] = []  # the nodes of the rules still running, innermost last

    def peek(self) -> str:
        """The next character, or "" at the end of the input."""
        return self.text.get(self.pos) if self.pos < self.text.size() else ""

    def add(self, parent: TracedNode | None, label: str) -> TracedNode:
        """A new node, hung under `parent` after its other children."""
        node = self.tree.create(0, label)
        if parent is not None:
            parent.set_children(parent.children() + [node])
        return node

    def open(self, rule: str, parent: TracedNode | None) -> TracedNode:
        self.t.enter(rule, pos=self.pos)
        node = self.add(parent, rule)
        node.mark("active")
        self.pending.append(node)
        return node

    def close(self, node: TracedNode, value: int) -> None:
        node.note(f"={value}")
        node.mark("done")
        self.pending.pop()
        self.t.exit()

    def take(self, parent: TracedNode) -> str:
        """Consume the next character, which the caller has checked, as a leaf of the tree."""
        symbol = self.text.peek(self.pos)
        leaf = self.add(parent, symbol)
        leaf.mark("done")
        self.text.mark(self.pos, "done")
        self.pos += 1
        self.text.pointer("pos", self.pos)
        return symbol

    def fail(self, expected: str) -> None:
        if self.pos < self.text.size():
            self.text.mark(self.pos, "rejected")
        self.t.note(f"Syntax error at position {self.pos}: expected {expected}")
        raise ParseError(f"expected {expected} at position {self.pos}")

    def abandon(self) -> None:
        """After an error, the rules still running fail too, innermost first."""
        while self.pending:
            self.pending.pop().mark("rejected")
            self.t.exit()

    def parse(self) -> int:
        """The value of the whole input. Raises ParseError if it is not an expression."""
        self.text.pointer("pos", 0)
        value = self.expr(None)
        if self.pos < self.text.size():
            self.fail("an operator or the end")
        return value

    def expr(self, parent: TracedNode | None) -> int:
        node = self.open("expr", parent)
        value = self.term(node)
        while self.peek() in ("+", "-"):
            op = self.take(node)
            right = self.term(node)
            value = value + right if op == "+" else value - right
        self.close(node, value)
        return value

    def term(self, parent: TracedNode) -> int:
        node = self.open("term", parent)
        value = self.factor(node)
        while self.peek() == "*":
            self.take(node)
            value *= self.factor(node)
        self.close(node, value)
        return value

    def factor(self, parent: TracedNode) -> int:
        node = self.open("factor", parent)
        ahead = self.peek()
        if ahead == "(":
            self.take(node)
            value = self.expr(node)
            if self.peek() != ")":
                self.fail(")")
            self.take(node)
        elif ahead != "" and ahead.isdigit():
            value = ord(self.take(node)) - ord("0")
        else:
            self.fail("a digit or (")
        self.close(node, value)
        return value


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Being parsed")
    t.legend("done", "Parsed")
    t.legend("rejected", "Failed")
    text = t.text("input", input["expression"])
    parser = Parser(text, t)
    try:
        value = parser.parse()
    except ParseError:
        parser.abandon()
        return
    t.set("value", value)
