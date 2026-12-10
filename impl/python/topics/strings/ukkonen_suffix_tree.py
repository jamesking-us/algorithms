"""Ukkonen's algorithm: build the suffix tree of a text online, one character at a time, in O(n)."""

from algoviz import TracedNode, TracedText, Tracer

ROOT = 0


class SuffixTree:
    """A compressed trie of every suffix of the text. Each link carries a piece of the text, kept
    as two positions: `start`, and `stop` for an internal node or the global end for a leaf.

    The active point (node, edge, length) is where the next suffix to be added ends: `length`
    characters down the link out of `node` that begins with the character at position `edge`.
    `remainder` counts the suffixes still waiting to be added.
    """

    def __init__(self, text: TracedText, t: Tracer) -> None:
        self.text = text
        self.s = text.to_string()
        self.t = t
        self.tree = t.nodes("suffix tree", "tree")
        self.start: list[int] = []
        self.stop: list[int] = []  # the last position of an internal node's link; unused for a leaf
        self.is_leaf: list[bool] = []
        self.link: list[int] = []  # the suffix link of an internal node
        self.parent: list[int] = []
        self.children: list[dict[str, int]] = []  # by first character of the link
        self.drawn: list[str] = []  # the label the link from the parent is drawn with
        self.visual: list[TracedNode] = []
        self.names: list[str] = []
        self.leaves: list[int] = []  # in the order made
        self.end = -1  # the global end: every leaf's link runs to here
        self.internal = 0  # internal nodes made so far, named A, B, C...
        self.new_node(-1, -1, False, "R")
        self.active_node = ROOT
        self.active_edge = 0
        self.active_length = 0
        self.remainder = 0

    def new_node(self, start: int, stop: int, leaf: bool, name: str) -> int:
        v = len(self.start)
        self.start.append(start)
        self.stop.append(stop)
        self.is_leaf.append(leaf)
        self.link.append(ROOT)
        self.parent.append(-1)
        self.children.append({})
        self.drawn.append("")
        self.names.append(name)
        self.visual.append(self.tree.create(v, name))
        return v

    def last(self, v: int) -> int:
        return self.end if self.is_leaf[v] else self.stop[v]

    def edge_length(self, v: int) -> int:
        return self.last(v) - self.start[v] + 1

    def hang(self, above: int, v: int) -> None:
        """Make v the child of `above` on the link that begins with v's first character, and draw that link."""
        label = self.s[self.start[v] : self.last(v) + 1]
        self.children[above][label[0]] = v
        self.visual[above].set_child(label, self.visual[v])
        if self.parent[v] == above and self.drawn[v] != "" and self.drawn[v] != label:
            self.visual[above].set_child(self.drawn[v], None)  # the old drawing of the same link
        self.parent[v] = above
        self.drawn[v] = label

    def set_link(self, v: int, target: int) -> None:
        self.link[v] = target
        self.visual[v].note("→" + self.names[target])

    def show_active(self) -> None:
        edge = self.s[self.active_edge] if self.active_length > 0 else "-"
        self.tree.pointer("active", self.visual[self.active_node])
        self.t.set("active point", f"({self.names[self.active_node]}, {edge}, {self.active_length})")

    def show_remainder(self, i: int) -> None:
        self.t.set("remainder", self.remainder)
        self.text.range("remainder", i - self.remainder + 1, i)

    def extend(self, i: int) -> None:
        """Phase i: add every suffix that ends with the character at position i."""
        self.end = i  # rule 1: every leaf grows by one character, and no leaf is visited
        self.redraw_leaves()
        self.remainder += 1
        self.show_remainder(i)
        last_new = -1  # the internal node made last in this phase, waiting for its suffix link
        while self.remainder > 0:
            if self.active_length == 0:
                self.active_edge = i
            c = self.text.get(self.active_edge)
            if c not in self.children[self.active_node]:
                # Rule 2: nothing leaves the active node with this character. Hang a new leaf there.
                self.new_leaf(self.active_node, i)
                if last_new >= 0:
                    self.set_link(last_new, self.active_node)
                    last_new = -1
            else:
                nxt = self.children[self.active_node][c]
                length = self.edge_length(nxt)
                if self.active_length >= length:
                    # The active point lies beyond this link: walk down to the node at its end and try again.
                    self.active_edge += length
                    self.active_length -= length
                    self.active_node = nxt
                    self.show_active()
                    continue
                if self.text.equal(self.start[nxt] + self.active_length, self.text, i):
                    # Rule 3: the suffix is already in the tree. So are all shorter ones: the phase ends.
                    if last_new >= 0:
                        self.set_link(last_new, self.active_node)
                        last_new = -1
                    self.active_length += 1
                    self.show_active()
                    self.t.note(f"'{self.s[i]}' already follows the active point: rule 3, the phase ends "
                                f"with {self.remainder} suffix{'es' if self.remainder > 1 else ''} still to add")
                    break
                # Rule 2 inside a link: split it at the active point and hang a new leaf from the new node.
                split = self.split(nxt)
                self.new_leaf(split, i)
                if last_new >= 0:
                    self.set_link(last_new, split)
                last_new = split
            self.remainder -= 1
            self.show_remainder(i)
            if self.active_node == ROOT and self.active_length > 0:
                self.active_length -= 1  # the next suffix is one character shorter: drop its first character
                self.active_edge = i - self.remainder + 1
            elif self.active_node != ROOT:
                self.active_node = self.link[self.active_node]  # the same place for the next shorter suffix
            self.show_active()

    def new_leaf(self, above: int, i: int) -> int:
        leaf = self.new_node(i, -1, True, str(i - self.remainder + 1))  # named by the suffix it ends
        self.leaves.append(leaf)
        self.hang(above, leaf)
        return leaf

    def split(self, nxt: int) -> int:
        """Put a new internal node on the link to `nxt`, `active_length` characters down."""
        above = self.active_node
        old = self.drawn[nxt]
        self.t.note(f"Split the link \"{old}\" after \"{old[: self.active_length]}\"")
        mid = self.new_node(self.start[nxt], self.start[nxt] + self.active_length - 1, False, chr(ord("A") + self.internal))
        self.internal += 1
        self.hang(above, mid)
        self.start[nxt] += self.active_length
        self.hang(mid, nxt)
        self.visual[above].set_child(old, None)
        return mid

    def redraw_leaves(self) -> None:
        """Only the drawing: each leaf's link ends at the global end, so in memory nothing changes."""
        for leaf in self.leaves:
            self.hang(self.parent[leaf], leaf)


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Leaf")
    text = t.text("text", input["text"])
    tree = SuffixTree(text, t)
    tree.tree.pointer("root", tree.visual[ROOT])
    tree.show_active()
    for i in range(text.size()):
        text.pointer("i", i)
        t.set("end", i)
        tree.extend(i)
    text.pointer("i", -1)
    if tree.remainder > 0:  # only when the text does not end with a unique character
        text.range("remainder", 0, -1)
    for leaf in tree.leaves:
        tree.visual[leaf].mark("done")
    t.note(f"{len(tree.leaves)} leaves, one for each suffix, and the $ keeps every suffix from ending inside another")
