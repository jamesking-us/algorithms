"""LZW compression: grow a dictionary of phrases while coding, and send only the numbers of phrases."""

from algoviz import TracedList, TracedNode, TracedNodes, TracedText, Tracer


class Dictionary:
    """The phrases with their codes, kept as a trie: the path from the root to a node spells its phrase.

    The node of a phrase is labelled with the phrase and shows its code beside it. A phrase
    one character longer is a child of it, reached through a link named by that character.
    """

    def __init__(self, alphabet: str, t: Tracer) -> None:
        self.nodes: TracedNodes = t.nodes("dictionary", "tree")
        self.root = self.nodes.create(-1, "·")
        self.phrases: list[str] = []  # by code
        self.by_code: list[TracedNode] = []
        for ch in alphabet:
            self.add(self.root, ch)

    def add(self, parent: TracedNode, ch: str) -> TracedNode:
        """Give the phrase of `parent` followed by `ch` the next free code."""
        code = len(self.phrases)
        phrase = ("" if parent is self.root else self.phrases[parent.peek()]) + ch
        node = self.nodes.create(code, phrase)
        node.note(str(code))
        parent.set_child(ch, node)
        self.phrases.append(phrase)
        self.by_code.append(node)
        return node

    def size(self) -> int:
        return len(self.phrases)


def compress(source: TracedText, dictionary: Dictionary, output: TracedList) -> list[int]:
    """Read the longest phrase already in the dictionary, send its code, and add that phrase plus the next character."""
    nodes = dictionary.nodes
    n = source.size()
    start = 0  # where the current phrase begins
    node = dictionary.root.child(source.get(0))
    nodes.pointer("phrase", node)
    source.range("phrase", 0, 0)
    for i in range(1, n):
        ch = source.get(i)
        longer = node.child(ch)
        if longer is not None:
            node = longer  # the phrase so far, one character longer, is known: keep going
            nodes.pointer("phrase", node)
            source.range("phrase", start, i)
            continue
        output.append(node.value)  # the longest known phrase ends before i: send its code
        source.range("sent", 0, i - 1)
        dictionary.add(node, ch)
        start = i
        node = dictionary.root.child(ch)
        nodes.pointer("phrase", node)
        source.range("phrase", i, i)
    output.append(node.value)
    source.range("sent", 0, n - 1)
    source.range("phrase", 0, -1)
    nodes.drop("phrase")
    return output.to_list()


def decompress(codes: TracedList, dictionary: Dictionary, alphabet_size: int, decoded: TracedText, t: Tracer) -> str:
    """Rebuild the text and, one step behind the encoder, the same dictionary.

    The decoder starts knowing only the single characters, marked as learned. Each code
    teaches it one more phrase: the phrase before followed by the first character of this one.
    """
    nodes = dictionary.nodes
    for code in range(alphabet_size):
        dictionary.by_code[code].mark("visited")
    known = alphabet_size
    previous = ""
    for k in range(codes.size()):
        code = codes.get(k)
        t.set("code", code)
        if code < known:
            phrase = dictionary.phrases[code]
        else:
            # The encoder added this code just before sending it: the phrase before, plus its own first character.
            t.note(f"Code {code} is not known yet: it can only be {previous} plus its own first character, {previous[0]}")
            phrase = previous + previous[0]
        nodes.pointer("code", dictionary.by_code[code])
        decoded.append(phrase)
        if previous != "":
            dictionary.by_code[known].mark("visited")  # learned: the phrase before plus the first character of this one
            known += 1
        previous = phrase
    nodes.drop("code")
    t.set("code", None)
    t.note(f"The decoder rebuilt the text and learned the same {dictionary.size()} phrases")
    return decoded.to_string()


def run(input: dict, t: Tracer) -> None:
    text = input["text"]
    alphabet = "".join(sorted(set(text)))  # a real coder starts with all 256 byte values
    t.legend("visited", "Learned")
    source = t.text("input", text)
    dictionary = Dictionary(alphabet, t)
    output = t.list("output")
    codes = compress(source, dictionary, output)
    t.note(f"{len(text)} characters became {len(codes)} codes")
    decoded = t.text("decoded", "")
    decompress(output, dictionary, len(alphabet), decoded, t)
