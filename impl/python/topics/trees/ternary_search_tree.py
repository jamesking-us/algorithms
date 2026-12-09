"""A ternary search tree: a trie whose nodes hold one letter and three links, to smaller letters, to the next letter, and to larger letters."""

from algoviz import TracedNode, Tracer

LESS = "<"  # to letters that come before this one, in the same position of a word
MATCH = "="  # to the next letter of the words that have this letter here
MORE = ">"  # to letters that come after this one, in the same position


class TernarySearchTree:
    """Stores words: non-empty strings of lowercase letters.

    Each node holds one letter (its value is the letter's character code). Along the
    `<` and `>` links the letters of one position form a binary search tree; following
    `=` moves on to the next position. A word is stored if its walk ends at a marked node.
    """

    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.nodes = t.nodes("tree", layout="tree")
        self.root: TracedNode | None = None
        self.ends_word: list[bool] = []  # does a word end at this node? By node id.
        self.marked: list[TracedNode] = []  # word ends the last prefix search marked as found

    def insert(self, word: str) -> bool:
        """Add a word, creating the nodes its walk is missing. Returns False if it was already there."""
        self._clear_marks()
        self.t.note(f'Insert "{word}"')
        if self.root is None:
            self.root = self._create(word[0])
            self.nodes.pointer("root", self.root)
        cur = self.root
        i = 0
        self.t.set("letter", word[i])
        while True:
            self.nodes.pointer("cur", cur)
            here = cur.value
            letter = ord(word[i])
            if letter < here:
                side = LESS
            elif letter > here:
                side = MORE
            elif i == len(word) - 1:
                break  # the last letter matches: the word ends at this node
            else:
                side = MATCH
                i += 1
                self.t.set("letter", word[i])
            child = cur.child(side)
            if child is None:
                child = self._create(word[i])
                cur.set_child(side, child)
            cur = child
        added = not self.ends_word[cur.id]
        if added:
            self.ends_word[cur.id] = True
            cur.mark("done")
        else:
            self.t.note(f'"{word}" is already stored: nothing changes')
        self.nodes.drop("cur")
        return added

    def contains(self, word: str) -> bool:
        """Is exactly this word stored?"""
        self._clear_marks()
        self.t.note(f'Search for "{word}"')
        end = self._walk(word)
        found = end is not None and self.ends_word[end.id]
        if found:
            self.t.note(f'A word ends here: "{word}" is stored')
        elif end is not None:
            self.t.note(f'No word ends here: "{word}" is only the start of longer words')
        if self.root is not None:
            self.nodes.drop("cur")
        return found

    def with_prefix(self, prefix: str) -> list[str]:
        """Every stored word that starts with `prefix`, in alphabetical order."""
        self._clear_marks()
        self.t.note(f'Find the words that start with "{prefix}"')
        found: list[str] = []
        end = self._walk(prefix)
        if end is not None:
            self.t.note(f'Every word that starts with "{prefix}" ends at this node or below its "=" link')
            if self.ends_word[end.id]:
                self._found(end, prefix, found)
            self._collect(end.child(MATCH), prefix, found)
        self.t.set("found", ", ".join(found) if found else "none")
        if self.root is not None:
            self.nodes.drop("cur")
        return found

    def _walk(self, text: str) -> TracedNode | None:
        """Follow the letters of `text` down from the root. Returns the node of its last letter, or None."""
        cur = self.root
        i = 0
        self.t.set("letter", text[i])
        while cur is not None:
            self.nodes.pointer("cur", cur)
            here = cur.value
            letter = ord(text[i])
            if letter < here:
                side = LESS
            elif letter > here:
                side = MORE
            elif i == len(text) - 1:
                return cur
            else:
                side = MATCH
                i += 1
                self.t.set("letter", text[i])
            child = cur.child(side)
            if child is None:
                self.t.note(f'No "{side}" link here: nothing stored starts with "{text[:i + 1]}"')
            cur = child
        return None

    def _collect(self, node: TracedNode | None, prefix: str, found: list[str]) -> None:
        """Add every word in this subtree to `found`, in alphabetical order: `<` side, this node, `=` side, `>` side."""
        if node is None:
            return
        self._collect(node.child(LESS), prefix, found)
        self.nodes.pointer("cur", node)
        word = prefix + chr(node.peek())
        if self.ends_word[node.id]:
            self._found(node, word, found)
        self._collect(node.child(MATCH), word, found)
        self._collect(node.child(MORE), prefix, found)

    def _found(self, node: TracedNode, word: str, found: list[str]) -> None:
        found.append(word)
        node.mark("path")
        self.marked.append(node)

    def _create(self, letter: str) -> TracedNode:
        self.ends_word.append(False)
        return self.nodes.create(ord(letter), letter)

    def _clear_marks(self) -> None:
        """Found words go back to being plain word ends."""
        for node in self.marked:
            node.mark("done")
        self.marked = []

    def words(self) -> list[str]:
        """Every stored word in alphabetical order, untraced."""
        found: list[str] = []

        def walk(node: TracedNode | None, prefix: str) -> None:
            if node is None:
                return
            walk(node.child(LESS), prefix)
            word = prefix + chr(node.peek())
            if self.ends_word[node.id]:
                found.append(word)
            walk(node.child(MATCH), word)
            walk(node.child(MORE), prefix)

        walk(self.root, "")
        return found


def run(input: dict, t: Tracer) -> None:
    tree = TernarySearchTree(t)
    for name, word in input["operations"]:
        if name == "insert":
            tree.insert(word)
        elif name == "contains":
            tree.contains(word)
        elif name == "with_prefix":
            tree.with_prefix(word)
