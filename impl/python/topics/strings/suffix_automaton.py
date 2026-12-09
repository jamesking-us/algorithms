"""Suffix automaton: the smallest automaton that accepts every substring of a text, built one character at a time."""

from algoviz import TracedNode, TracedText, Tracer

LEN, LINK = 0, 1  # the columns of the table of states


class SuffixAutomaton:
    """States joined by transitions, each labelled with a character.

    A state stands for a set of substrings that end at the same places in the text. `len` is
    the length of the longest of them, and the suffix `link` leads to the state of the longest
    suffix that ends at more places. Reading a substring from state 0 along the transitions
    always ends in a state; reading anything else falls off.
    """

    def __init__(self, text: TracedText, t: Tracer) -> None:
        self.t = t
        self.alphabet = sorted(set(text.to_string()))
        rows = max(text.size() + 1, 2 * text.size() - 1)  # the most states a text of n characters can need
        self.table = t.table("states", [str(s) for s in range(rows)], ["len", "link"])
        self.graph = t.nodes("automaton", "tree")
        self.nodes: list[TracedNode] = []  # node s is state s
        self.last = self.new_state(0)  # state 0 stands for the empty string
        self.table.set(0, LINK, -1)

    def new_state(self, length: int) -> int:
        node = self.graph.create(len(self.nodes))
        self.nodes.append(node)
        self.table.set(node.id, LEN, length)
        return node.id

    def follow(self, p: int, name: str) -> int:
        """The suffix link of state p, shown by moving the pointer `name` there (-1 from state 0)."""
        p = self.table.get(p, LINK)
        if p >= 0:
            self.graph.pointer(name, self.nodes[p])
        return p

    def extend(self, letter: str) -> None:
        """Add one character to the end of the text read so far."""
        last_len = self.table.get(self.last, LEN)
        cur = self.new_state(last_len + 1)
        self.graph.pointer("cur", self.nodes[cur])
        # Every suffix of the old text that cannot yet be followed by the letter gets a transition to cur.
        p = self.last
        self.graph.pointer("p", self.nodes[p])
        while p >= 0 and self.nodes[p].child(letter) is None:
            self.nodes[p].set_child(letter, self.nodes[cur])
            p = self.follow(p, "p")
        if p < 0:
            self.table.set(cur, LINK, 0)  # no shorter suffix occurred before: link to the empty string
        else:
            q = self.nodes[p].child(letter).id
            self.graph.pointer("q", self.nodes[q])
            p_len = self.table.get(p, LEN)
            q_len = self.table.get(q, LEN)
            if p_len + 1 == q_len:
                self.table.set(cur, LINK, q)  # q's longest string is exactly the suffix: link to it
            else:
                # q also holds longer strings that do not end here: split off a clone for the shorter ones.
                clone = self.new_state(p_len + 1)
                self.graph.pointer("clone", self.nodes[clone])
                q_link = self.table.get(q, LINK)
                self.table.set(clone, LINK, q_link)
                for c in self.alphabet:
                    target = self.nodes[q].child(c)
                    if target is not None:
                        self.nodes[clone].set_child(c, target)
                while p >= 0 and self.nodes[p].child(letter) is self.nodes[q]:
                    self.nodes[p].set_child(letter, self.nodes[clone])
                    p = self.follow(p, "p")
                self.table.set(q, LINK, clone)
                self.table.set(cur, LINK, clone)
                self.graph.drop("clone")
            self.graph.drop("q")
        self.graph.drop("p")
        self.last = cur
        self.graph.pointer("last", self.nodes[cur])

    def mark_suffixes(self) -> None:
        """The states of the text's suffixes: last, and everything along its suffix links."""
        p = self.last
        while p > 0:
            self.nodes[p].mark("done")
            p = self.table.get(p, LINK)

    def count_distinct(self) -> int:
        """Each state s stands for len[s] - len[link[s]] different substrings, and no two states share one."""
        total = 0
        for s in range(1, len(self.nodes)):
            longest = self.table.get(s, LEN)
            link = self.table.get(s, LINK)
            shortest = self.table.get(link, LEN) + 1
            total += longest - shortest + 1
            self.t.set("distinct substrings", total)
        return total


def run(input: dict, t: Tracer) -> None:
    text = t.text("text", input["text"])
    automaton = SuffixAutomaton(text, t)
    for i in range(text.size()):
        text.pointer("i", i)
        automaton.extend(text.get(i))
        text.range("read", 0, i)
    text.pointer("i", -1)
    automaton.graph.drop("cur")
    t.note("Mark the final states: from last along the suffix links, the states that reading a suffix of the text ends in")
    automaton.mark_suffixes()
    automaton.count_distinct()
