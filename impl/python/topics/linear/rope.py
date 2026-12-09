"""A rope: a long string kept as a binary tree of short pieces, so that joining two strings,
cutting one in two, inserting and deleting move a few links instead of copying the text."""

from algoviz import TracedNode, Tracer


class Rope:
    """A string as a tree. A leaf holds a piece of the text; its value is the piece's length.

    Every other node has two children, and its value is its weight: the number of characters
    under its left child. The tree is not rebalanced.
    """

    def __init__(self, t: Tracer, pieces: list[str]) -> None:
        self.t = t
        self.nodes = t.nodes("rope", layout="tree")
        self.text: list[str] = []  # text[id] is the piece held by leaf number id
        self.root = self._build(pieces, 0, len(pieces))
        self.nodes.pointer("root", self.root)

    def _leaf(self, piece: str) -> TracedNode:
        """A new leaf holding a piece of text."""
        node = self.nodes.create(len(piece), label=piece)
        while len(self.text) <= node.id:
            self.text.append("")
        self.text[node.id] = piece
        return node

    def _build(self, pieces: list[str], lo: int, hi: int) -> TracedNode | None:
        """A balanced tree over pieces[lo:hi], or None if there are none."""
        if lo == hi:
            return None
        if hi - lo == 1:
            return self._leaf(pieces[lo])
        mid = (lo + hi) // 2
        left = self._build(pieces, lo, mid)
        right = self._build(pieces, mid, hi)
        weight = self._length(left)
        node = self.nodes.create(weight)
        node.left = left
        node.right = right
        return node

    def _length(self, node: TracedNode | None) -> int:
        """How many characters are under a node: its own value plus those of the nodes down its right side."""
        total = 0
        while node is not None:
            total += node.value  # a weight counts the left subtree, so only the right one is still to add
            node = node.right
        return total

    def index(self, i: int) -> str:
        """The character at position i, counting from 0. The position must exist."""
        node = self.root
        self.t.set("i", i)
        self.nodes.pointer("cur", node)
        while node.left is not None:
            weight = node.value
            if i < weight:
                node = node.left
            else:
                i -= weight  # skip the whole left subtree
                self.t.set("i", i)
                node = node.right
            self.nodes.pointer("cur", node)
        letter = self.text[node.id][i]
        self.nodes.drop("cur")
        return letter

    def concat(self, pieces: list[str]) -> None:
        """Join a second rope, built from `pieces`, to the end of this one."""
        other = self._build(pieces, 0, len(pieces))
        if other is not None:
            self.nodes.pointer("tail", other)
            self._join(other)
            self.nodes.drop("tail")

    def _join(self, other: TracedNode | None) -> None:
        """Concatenate: one new root above this rope and the tree `other`. No text is copied."""
        if other is None:
            return
        if self.root is None:
            self.root = other
            self.nodes.pointer("root", self.root)
            return
        weight = self._length(self.root)
        node = self.nodes.create(weight)
        self.nodes.pointer("root", node)
        node.left = self.root
        node.right = other
        self.root = node

    def split(self, i: int) -> TracedNode | None:
        """Cut the rope after its first i characters. It keeps those; the rest is returned as a tree of its own."""
        tail = self._cut(i)
        if tail is not None:
            self.nodes.pointer("tail", tail)
        return tail

    def discard(self, tail: TracedNode | None) -> None:
        """Throw away a tree that `split` returned."""
        if tail is not None:
            self.nodes.drop("tail")
            self._release(tail)

    def _cut(self, i: int) -> TracedNode | None:
        """Split, without showing where the second tree is."""
        first, second = self._split(self.root, i)
        if first is not self.root:
            self.root = first
            self.nodes.pointer("root", self.root)
        return second

    def _split(self, node: TracedNode | None, i: int) -> tuple[TracedNode | None, TracedNode | None]:
        """Cut the tree under `node` after its first i characters: (the part before, the part after)."""
        if node is None or i == 0:
            return None, node
        if node.left is None:
            piece = self.text[node.id]
            if i == len(piece):
                return node, None
            # The cut falls inside this piece: two shorter leaves replace it.
            first = self._leaf(piece[:i])
            second = self._leaf(piece[i:])
            self.nodes.free(node)
            return first, second
        weight = node.value
        if i < weight:
            # The cut is in the left subtree: this node keeps what is after the cut.
            first, second = self._split(node.left, i)
            if node.left is not second:
                node.left = second
            node.value = weight - i
            return first, node
        if i == weight:
            # The cut falls exactly between the two subtrees: this node is not needed any more.
            first = node.left
            second = node.right
            self.nodes.free(node)
            return first, second
        # The cut is in the right subtree: this node keeps what is before the cut.
        first, second = self._split(node.right, i - weight)
        if second is not None and node.right is not first:
            node.right = first
        return node, second

    def insert(self, i: int, piece: str) -> None:
        """Put a piece of text, not empty, in before position i: one split and two concatenations."""
        tail = self.split(i)
        leaf = self._leaf(piece)
        self._join(leaf)
        if tail is not None:
            self._join(tail)
            self.nodes.drop("tail")

    def delete(self, i: int, j: int) -> None:
        """Remove the characters from position i up to but not including j: two splits and one concatenation."""
        tail = self.split(j)
        middle = self._cut(i)
        self._release(middle)
        if tail is not None:
            self._join(tail)
            self.nodes.drop("tail")

    def _release(self, node: TracedNode | None) -> None:
        """Free every node of a tree that has been cut off."""
        if node is None:
            return
        self._release(node.left)
        self._release(node.right)
        self.nodes.free(node)

    def string_under(self, node: TracedNode | None) -> str:
        """The text under a node, read off its leaves from left to right. Untraced."""
        if node is None:
            return ""
        if node.left is None:
            return self.text[node.id]
        return self.string_under(node.left) + self.string_under(node.right)

    def to_string(self) -> str:
        """The whole text. Untraced."""
        return self.string_under(self.root)


def run(input: dict, t: Tracer) -> None:
    rope = Rope(t, input["pieces"])
    t.set("text", rope.to_string())
    cut_off = None  # what the last split cut off: shown until the next operation
    for operation in input["operations"]:
        name = operation[0]
        rope.discard(cut_off)
        cut_off = None
        if name == "index":
            letter = rope.index(operation[1])
            t.note(f'Character {operation[1]} is "{letter}"')
        elif name == "concat":
            rope.concat(operation[1])
            t.set("text", rope.to_string())
        elif name == "split":
            cut_off = rope.split(operation[1])
            t.set("text", rope.to_string())
            t.note(f'Split after {operation[1]} characters: "{rope.to_string()}" and "{rope.string_under(cut_off)}"')
        elif name == "insert":
            i, piece = operation[1], operation[2]
            t.note(f'Insert "{piece}" before character {i}: split there, then join on the piece and the rest')
            rope.insert(i, piece)
            t.set("text", rope.to_string())
        elif name == "delete":
            i, j = operation[1], operation[2]
            t.note(f"Delete characters {i} up to {j}: split at both ends, then join the outer parts")
            rope.delete(i, j)
            t.set("text", rope.to_string())
