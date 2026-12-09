"""CYK parsing: decide whether a grammar in Chomsky normal form derives a sentence, shortest pieces first."""

from algoviz import TracedNode, TracedNodes, Tracer


class Parser:
    """A grammar in Chomsky normal form. Every rule is either A -> B C (`binary`, as indices into
    `nonterminals`) or A -> a (`unary`: a nonterminal index and one character). The first
    nonterminal is the start symbol."""

    def __init__(self, t: Tracer, nonterminals: list[str], binary: list[tuple[int, int, int]],
                 unary: list[tuple[int, str]], sentence: str) -> None:
        self.t = t
        self.nonterminals = nonterminals
        self.binary = binary
        self.unary = unary
        self.n = len(sentence)
        # One row per nonterminal and one column per piece of the sentence, shortest pieces first.
        # A 1 in row A, column "aab" means that A derives "aab".
        pieces = [sentence[start:start + length] for length in range(1, self.n + 1)
                  for start in range(self.n - length + 1)]
        self.derives = t.table("derives", nonterminals, pieces)
        self.words = t.text("sentence", sentence)

    def column(self, start: int, length: int) -> int:
        """The column of the piece that starts at `start` and is `length` characters long."""
        before = 0
        for shorter in range(1, length):
            before += self.n - shorter + 1  # the number of pieces that are `shorter` long
        return before + start

    def parse(self) -> bool:
        """Fill the table and report whether the start symbol derives the whole sentence."""
        for start in range(self.n):
            ch = self.words.get(start)
            for head, terminal in self.unary:
                if terminal == ch:
                    self.derives.set(head, self.column(start, 1), 1)

        for length in range(2, self.n + 1):
            for start in range(self.n - length + 1):
                piece = self.column(start, length)
                for split in range(1, length):  # the first `split` characters, then the rest
                    self.words.range("left", start, start + split - 1)
                    self.words.range("right", start + split, start + length - 1)
                    first = self.column(start, split)
                    rest = self.column(start + split, length - split)
                    for head, left, right in self.binary:
                        if (self.derives.value(head, piece) == 0 and self.derives.get(left, first) == 1
                                and self.derives.get(right, rest) == 1):
                            self.derives.set(head, piece, 1)  # head -> left right fits this split
        self.words.range("left", 1, 0)
        self.words.range("right", 1, 0)

        whole = self.column(0, self.n)
        if self.derives.value(0, whole) == 0:
            self.derives.mark(0, whole, "rejected")
            self.t.set("accepted", "no")
            return False
        self.t.set("accepted", "yes")
        tree = self.t.nodes("parse tree", "tree")
        self.grow(tree, tree.create(0, self.nonterminals[0]), 0, 0, self.n)
        return True

    def grow(self, tree: TracedNodes, node: TracedNode, head: int, start: int, length: int) -> None:
        """Hang below `node` one way in which nonterminal `head` derives the piece, and mark the cells it uses."""
        self.derives.mark(head, self.column(start, length), "path")
        if length == 1:
            node.set_children([tree.create(0, self.words.peek(start))])
            return
        for split in range(1, length):
            first = self.column(start, split)
            rest = self.column(start + split, length - split)
            for rule_head, left, right in self.binary:
                if (rule_head == head and self.derives.value(left, first) == 1
                        and self.derives.value(right, rest) == 1):
                    left_node = tree.create(0, self.nonterminals[left])
                    right_node = tree.create(0, self.nonterminals[right])
                    node.set_children([left_node, right_node])
                    self.grow(tree, left_node, left, start, split)
                    self.grow(tree, right_node, right, start + split, length - split)
                    return


def describe(nonterminals: list[str], binary: list[tuple[int, int, int]], unary: list[tuple[int, str]]) -> str:
    """The grammar in one line, such as "S -> A B | B C; A -> a"."""
    lines = []
    for k in range(len(nonterminals)):
        options = [nonterminals[left] + " " + nonterminals[right] for head, left, right in binary if head == k]
        options += [terminal for head, terminal in unary if head == k]
        if options:
            lines.append(nonterminals[k] + " -> " + " | ".join(options))
    return "; ".join(lines)


def cyk(nonterminals: list[str], binary: list[list[str]], unary: list[list[str]], sentence: str, t: Tracer) -> bool:
    """Does the grammar derive the sentence? Rules come as names: ["S", "A", "B"] is S -> A B and
    ["A", "a"] is A -> a. The sentence has at least one character."""
    binary_rules = [(nonterminals.index(h), nonterminals.index(l), nonterminals.index(r)) for h, l, r in binary]
    unary_rules = [(nonterminals.index(h), terminal) for h, terminal in unary]
    t.note("Grammar: " + describe(nonterminals, binary_rules, unary_rules))
    return Parser(t, nonterminals, binary_rules, unary_rules, sentence).parse()


def run(input: dict, t: Tracer) -> None:
    cyk(input["nonterminals"], input["binary"], input["unary"], input["sentence"], t)
