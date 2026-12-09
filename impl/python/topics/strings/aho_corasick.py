"""Aho-Corasick: find every occurrence of several patterns in one pass over a text."""

from algoviz import TracedNode, TracedText, Tracer

ALPHABET = "abcdefghijklmnopqrstuvwxyz"


class Automaton:
    """A trie of the patterns with a failure link at every node.

    The patterns are distinct, non-empty strings of lowercase letters. A node stands for the
    string spelled on the way down to it, and its failure link leads to the node for the
    longest proper suffix of that string that is also in the trie.
    """

    def __init__(self, patterns: list[str], t: Tracer) -> None:
        self.t = t
        self.patterns = patterns
        self.nodes = t.nodes("trie", layout="tree")
        # Four facts about every node, by node id.
        self.spelled: list[str] = []  # the letters from the root to the node
        self.ends: list[int] = []  # the pattern that ends at the node, or -1
        self.fail: list[TracedNode | None] = []  # where to carry on when no child fits
        self.output: list[TracedNode | None] = []  # the nearest node along the failure links where a pattern ends
        self.root = self.create("·", "")
        for index, pattern in enumerate(patterns):
            self.insert(index, pattern)
        self.link()

    def create(self, label: str, spelled: str) -> TracedNode:
        node = self.nodes.create(0, label)
        self.spelled.append(spelled)
        self.ends.append(-1)
        self.fail.append(None)
        self.output.append(None)
        return node

    def insert(self, index: int, pattern: str) -> None:
        """Add one pattern to the trie, as in any trie."""
        self.t.note(f'Insert "{pattern}"')
        cur = self.root
        self.nodes.pointer("cur", cur)
        for letter in pattern:
            child = cur.child(letter)
            if child is None:
                child = self.create(letter, self.spelled[cur.id] + letter)
                cur.set_child(letter, child)
            cur = child
            self.nodes.pointer("cur", cur)
        self.ends[cur.id] = index
        cur.mark("done")

    def link(self) -> None:
        """Give every node its failure link, level by level, so that shorter strings come first."""
        self.t.note("Failure links, level by level. A node with no note falls back to the root")
        queue = [self.root]
        head = 0
        while head < len(queue):
            node = queue[head]
            head += 1
            for letter in ALPHABET:
                child = node.child(letter)
                if child is None:
                    continue
                self.nodes.pointer("cur", child)
                if node is self.root:
                    target = self.root  # one letter has no proper suffix but the empty string
                    self.nodes.pointer("fall", target)
                else:
                    # The child's string is the parent's plus a letter, so its suffixes are the
                    # parent's suffixes plus that letter: start from the parent's failure link.
                    self.nodes.pointer("fall", self.fail[node.id])
                    target = self.step(self.fail[node.id], letter, "fall")
                self.fail[child.id] = target
                if target is not self.root:
                    child.note("→" + self.spelled[target.id])
                self.output[child.id] = target if self.ends[target.id] >= 0 else self.output[target.id]
                queue.append(child)
        self.nodes.drop("fall")
        self.nodes.drop("cur")

    def step(self, node: TracedNode, letter: str, tag: str) -> TracedNode:
        """The node for the longest suffix of node's string plus `letter` that is in the trie.

        Follows the child for the letter if there is one; otherwise falls back along failure
        links until there is one, or until the root. The pointer named `tag` shows the walk.
        """
        while node is not self.root and node.child(letter) is None:
            node = self.fail[node.id]
            self.nodes.pointer(tag, node)
        child = node.child(letter)
        if child is not None:
            node = child
            self.nodes.pointer(tag, node)
        return node

    def find_all(self, text: TracedText) -> list[tuple[int, int]]:
        """Every occurrence in the text, as (start position, index of the pattern), in the order found."""
        found: list[tuple[int, int]] = []
        shown: list[str] = []
        cur = self.root
        self.nodes.pointer("cur", cur)
        for i in range(text.size()):
            text.pointer("i", i)
            letter = text.get(i)
            cur = self.step(cur, letter, "cur")
            # Every pattern that ends here is a suffix of what cur spells: cur itself, then the output links.
            hit = cur if self.ends[cur.id] >= 0 else self.output[cur.id]
            while hit is not None:
                pattern = self.patterns[self.ends[hit.id]]
                start = i - len(pattern) + 1
                found.append((start, self.ends[hit.id]))
                shown.append(f"{pattern} at {start}")
                self.nodes.pointer("hit", hit)
                text.range("match", start, i)
                self.t.set("matches", ", ".join(shown))
                hit = self.output[hit.id]
            if self.ends[cur.id] >= 0 or self.output[cur.id] is not None:
                self.nodes.drop("hit")
        return found


def run(input: dict, t: Tracer) -> None:
    text = t.text("text", input["text"])
    automaton = Automaton(input["patterns"], t)
    found = automaton.find_all(text)
    if not found:
        t.note("None of the patterns occurs in the text")
