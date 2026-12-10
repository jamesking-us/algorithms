"""Generating balanced parentheses: every string of n pairs, by backtracking on two counts.

Add "(" while fewer than n have been opened, and ")" while fewer have been closed than opened.
With `prune` false the second rule becomes "while fewer than n have been closed", and every
complete string has to be checked at the end instead.
"""

from algoviz import TracedNode, TracedNodes, TracedText, Tracer


class Generator:
    def __init__(self, n: int, prune: bool, prefix: TracedText, tree: TracedNodes, t: Tracer) -> None:
        self.n = n
        self.prune = prune
        self.prefix = prefix  # the string built so far, edited in place
        self.tree = tree  # one node per prefix tried: "(" to the left, ")" to the right
        self.t = t
        self.found: list[str] = []

    def generate(self, node: TracedNode, opened: int, closed: int) -> None:
        self.t.enter("generate", open=opened, close=closed)
        if opened + closed == 2 * self.n:
            if self.prune or self.balanced():
                node.mark("done")
                self.found.append(self.prefix.to_string())
                self.t.set("found", len(self.found))
            else:
                node.mark("rejected")
            self.t.exit()
            return
        if opened < self.n:
            self.extend(node, "(", opened + 1, closed)
        limit = opened if self.prune else self.n
        if closed < limit:
            self.extend(node, ")", opened, closed + 1)
        self.t.exit()

    def extend(self, node: TracedNode, bracket: str, opened: int, closed: int) -> None:
        """Append the bracket, explore everything that follows it, then take it off again."""
        child = self.tree.create(0, bracket)
        if bracket == "(":
            node.left = child
        else:
            node.right = child
        self.prefix.append(bracket)
        self.generate(child, opened, closed)
        self.prefix.remove(self.prefix.size() - 1)  # backtrack

    def balanced(self) -> bool:
        """Read the string left to right: is no ")" ever without an earlier "(" to match?"""
        depth = 0
        for i in range(self.prefix.size()):
            depth += 1 if self.prefix.get(i) == "(" else -1
            if depth < 0:
                return False
        return True


def balanced_parentheses(n: int, prune: bool, t: Tracer) -> list[str]:
    """Every balanced string of n pairs of parentheses, in lexicographic order ("(" before ")")."""
    prefix = t.text("prefix", "")
    tree = t.nodes("choices", "tree")
    generator = Generator(n, prune, prefix, tree, t)
    generator.generate(tree.create(0, "*"), 0, 0)
    return generator.found


def run(input: dict, t: Tracer) -> None:
    balanced_parentheses(input["n"], input.get("prune", True), t)
