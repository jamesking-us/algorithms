"""A radix tree: a trie in which every chain of single children is squeezed into one link that carries a string."""

from algoviz import TracedNode, Tracer

ALPHABET = "abcdefghijklmnopqrstuvwxyz"


def common_prefix(a: str, b: str) -> int:
    """How many leading letters two strings share."""
    count = 0
    while count < len(a) and count < len(b) and a[count] == b[count]:
        count += 1
    return count


class RadixTree:
    """Stores words: non-empty strings of lowercase letters.

    Every link carries one or more letters, and the links out of one node all begin with
    different letters. Apart from the root, a node exists only where a word ends or where
    two or more words part: no node is there just to pass one letter on.
    """

    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.nodes = t.nodes("tree", layout="tree")
        self.ends_word: list[bool] = []  # does a word end at this node? By node id.
        self.labels: list[list[str]] = []  # by node id: the label of the link that starts with each letter, or ""
        self.marked: list[TracedNode] = []  # word ends still marked by the last prefix query
        self.inside = ""  # set by walk: the label of the link that the text ended inside, or ""
        self.beyond = ""  # set by walk: the letters of that link that lie beyond the end of the text
        self.root = self.create()

    def insert(self, word: str) -> bool:
        """Add a word. Returns False if it was already there."""
        self.clear_marks()
        self.t.note(f'Insert "{word}"')
        cur = self.root
        self.nodes.pointer("cur", cur)
        done = 0
        while done < len(word):
            self.progress(word, done)
            rest = word[done:]
            label = self.label_for(cur, rest[0])
            if label == "":
                # Nothing below starts with the next letter: the whole rest becomes one new link.
                leaf = self.create()
                self.link(cur, rest, leaf)
                cur = leaf
                done = len(word)
            else:
                shared = common_prefix(label, rest)
                child = cur.child(label)
                if shared < len(label):
                    child = self.split(cur, label, shared, rest)
                cur = child
                done += shared
            self.nodes.pointer("cur", cur)
        self.progress(word, done)
        added = not self.ends_word[cur.id]
        if added:
            self.ends_word[cur.id] = True
            cur.mark("done")
        else:
            self.t.note(f'"{word}" is already stored: nothing changes')
        self.nodes.drop("cur")
        return added

    def split(self, above: TracedNode, label: str, shared: int, rest: str) -> TracedNode:
        """Put a node on the link `label` below `above`, after its first `shared` letters. Returns the new node."""
        head = label[:shared]
        tail = label[shared:]
        if shared == len(rest):
            self.t.note(f'"{rest}" ends inside the link "{label}": split it into "{head}" and "{tail}" '
                        "to make a node where the word ends")
        else:
            self.t.note(f'The link "{label}" and "{rest}" part after "{head}": split it into "{head}" and "{tail}"')
        below = above.child(label)
        middle = self.create()
        self.link(middle, tail, below)
        above.set_child(label, None)
        self.link(above, head, middle)
        return middle

    def contains(self, word: str) -> bool:
        """Is exactly this word stored?"""
        self.clear_marks()
        self.t.note(f'Search for the word "{word}"')
        end = self.walk(word)
        found = False
        if end is not None:
            if self.inside != "":
                self.t.note(f'"{word}" ends inside the link "{self.inside}", where there is no node: it is not stored')
            elif self.ends_word[end.id]:
                found = True
                self.t.note(f'A word ends here: "{word}" is stored')
            else:
                self.t.note(f'No word ends here: "{word}" is only the start of longer words')
        self.nodes.drop("cur")
        return found

    def starts_with(self, prefix: str) -> list[str]:
        """Every stored word that begins with this prefix, in alphabetical order."""
        self.clear_marks()
        self.t.note(f'Find the words that start with "{prefix}"')
        self.t.set("found", "nothing")
        found: list[str] = []
        top = self.walk(prefix)
        if top is not None:
            if self.inside != "":
                self.nodes.pointer("cur", top)
                self.t.note(f'"{prefix}" ended inside the link "{self.inside}" above this node: every word at or below it '
                            f'starts with "{prefix}"')
            else:
                self.t.note(f'Every word at or below this node starts with "{prefix}"')
            self.collect(top, prefix + self.beyond, found)
        self.nodes.drop("cur")
        return found

    def walk(self, text: str) -> TracedNode | None:
        """Follow `text` down from the root.

        Returns the node where it ends. If it ends inside a link, returns the node below that
        link, and leaves the link's label in `inside` and its unused letters in `beyond`. Returns None
        if the tree parts from the text.
        """
        self.inside = ""
        self.beyond = ""
        cur = self.root
        self.nodes.pointer("cur", cur)
        done = 0
        while done < len(text):
            self.progress(text, done)
            rest = text[done:]
            label = self.label_for(cur, rest[0])
            if label == "":
                self.t.note(f'No link below this node starts with "{rest[0]}": nothing stored starts with "{text}"')
                return None
            shared = common_prefix(label, rest)
            if shared < len(label) and shared < len(rest):
                self.t.note(f'The link "{label}" and "{rest}" part after "{label[:shared]}": '
                            f'nothing stored starts with "{text}"')
                return None
            cur = cur.child(label)
            if shared < len(label):
                self.inside = label
                self.beyond = label[shared:]
                done = len(text)
            else:
                done += shared
                self.nodes.pointer("cur", cur)
        self.progress(text, done)
        return cur

    def collect(self, node: TracedNode, text: str, found: list[str]) -> None:
        """Visit the subtree under `node`, whose path spells `text`, and add its words to `found` in order."""
        if self.ends_word[node.id]:
            found.append(text)
            node.mark("path")
            self.marked.append(node)
            self.t.set("found", ", ".join(found))
        for letter in ALPHABET:
            label = self.label_for(node, letter)
            if label != "":
                below = node.child(label)
                self.nodes.pointer("cur", below)
                self.collect(below, text + label, found)

    def create(self) -> TracedNode:
        """A new node with no links."""
        self.ends_word.append(False)
        self.labels.append([""] * len(ALPHABET))
        return self.nodes.create(0, "·")

    def label_for(self, node: TracedNode, letter: str) -> str:
        """The label of the link below `node` that starts with `letter`, or "" if there is none."""
        return self.labels[node.id][ord(letter) - ord("a")]

    def link(self, above: TracedNode, label: str, below: TracedNode) -> None:
        """Hang `below` under `above` on a link that carries `label`, in place of any link with the same first letter."""
        self.labels[above.id][ord(label[0]) - ord("a")] = label
        above.set_child(label, below)

    def progress(self, text: str, done: int) -> None:
        """Show how much of the text has been matched: a bar stands between the matched letters and the rest."""
        self.t.set("matched", text[:done] + "|" + text[done:])

    def clear_marks(self) -> None:
        """Turn the word ends that the last prefix query marked back into plain word ends."""
        for node in self.marked:
            node.mark("done")
        self.marked.clear()

    def words(self) -> list[str]:
        """Every stored word in alphabetical order, untraced."""
        found: list[str] = []
        self.gather(self.root, "", found)
        return found

    def gather(self, node: TracedNode, text: str, found: list[str]) -> None:
        if self.ends_word[node.id]:
            found.append(text)
        for letter in ALPHABET:
            label = self.label_for(node, letter)
            if label != "":
                self.gather(node.child(label), text + label, found)


def run(input: dict, t: Tracer) -> None:
    tree = RadixTree(t)
    for name, word in input["operations"]:
        if name == "insert":
            tree.insert(word)
        elif name == "contains":
            tree.contains(word)
        elif name == "starts_with":
            tree.starts_with(word)
