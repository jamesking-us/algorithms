"""A trie: a tree of letters in which the path from the root to a node spells a prefix."""

from algoviz import TracedNode, Tracer

ALPHABET = "abcdefghijklmnopqrstuvwxyz"


class Trie:
    """Stores words: non-empty strings of lowercase letters."""

    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.nodes = t.nodes("trie", layout="tree")
        self.ends_word: list[bool] = []  # does a word end at this node? By node id.
        self.root = self.nodes.create(0, "·")
        self.ends_word.append(False)

    def insert(self, word: str) -> bool:
        """Add a word. Returns False if it was already there."""
        self.t.note(f'Insert "{word}"')
        cur = self.root
        self.nodes.pointer("cur", cur)
        for letter in word:
            child = cur.child(letter)
            if child is None:
                child = self.nodes.create(0, letter)
                self.ends_word.append(False)
                cur.set_child(letter, child)
            cur = child
            self.nodes.pointer("cur", cur)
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
        self.t.note(f'Search for the word "{word}"')
        end = self.walk(word)
        found = end is not None and self.ends_word[end.id]
        if found:
            self.t.note(f'A word ends here: "{word}" is stored')
        elif end is not None:
            self.t.note(f'No word ends here: "{word}" is only the start of longer words')
        self.nodes.drop("cur")
        return found

    def starts_with(self, prefix: str) -> bool:
        """Does any stored word begin with this prefix?"""
        self.t.note(f'Search for the prefix "{prefix}"')
        end = self.walk(prefix)
        if end is not None:
            self.t.note(f'Every letter was matched: at least one word starts with "{prefix}"')
        self.nodes.drop("cur")
        return end is not None

    def walk(self, text: str) -> TracedNode | None:
        """Follow the letters of `text` down from the root. Returns the node reached, or None."""
        cur = self.root
        self.nodes.pointer("cur", cur)
        for letter in text:
            child = cur.child(letter)
            if child is None:
                self.t.note(f'No "{letter}" below this node: nothing stored starts with "{text}"')
                return None
            cur = child
            self.nodes.pointer("cur", cur)
        return cur

    def words(self) -> list[str]:
        """Every stored word in alphabetical order, untraced."""
        found: list[str] = []
        self.collect(self.root, "", found)
        return found

    def collect(self, node: TracedNode, prefix: str, found: list[str]) -> None:
        if self.ends_word[node.id]:
            found.append(prefix)
        for letter in ALPHABET:
            child = node.child(letter)
            if child is not None:
                self.collect(child, prefix + letter, found)


def run(input: dict, t: Tracer) -> None:
    trie = Trie(t)
    for name, word in input["operations"]:
        if name == "insert":
            trie.insert(word)
        elif name == "contains":
            trie.contains(word)
        elif name == "starts_with":
            trie.starts_with(word)
