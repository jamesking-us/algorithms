"""LZ78 compression: send each new phrase as the number of the longest phrase already known and one more character."""

from algoviz import TracedGrid, TracedNode, TracedNodes, TracedText, Tracer

INDEX, CHAR = 0, 1  # the rows of the output table: one column for each pair sent
NONE = "-"  # the character of a last pair that has none: the input ended inside a known phrase


class Dictionary:
    """The phrases with their numbers, kept as a trie: the path from the root to a node spells its phrase.

    Phrase 0 is the empty phrase, at the root. A phrase one character longer is a child,
    reached through a link named by that character.
    """

    def __init__(self, t: Tracer) -> None:
        self.nodes: TracedNodes = t.nodes("dictionary", "tree")
        self.root = self.nodes.create(0, "·")
        self.root.note("0")
        self.phrases: list[str] = [""]  # by number
        self.by_index: list[TracedNode] = [self.root]

    def add(self, parent: TracedNode, ch: str) -> TracedNode:
        """Give the phrase of `parent` followed by `ch` the next number."""
        index = len(self.phrases)
        phrase = self.phrases[parent.peek()] + ch
        node = self.nodes.create(index, phrase)
        node.note(str(index))
        parent.set_child(ch, node)
        self.phrases.append(phrase)
        self.by_index.append(node)
        return node


def compress(source: TracedText, dictionary: Dictionary, output: TracedGrid) -> list[tuple[int, str]]:
    """Read the longest known phrase plus one character, send that as a pair, and add it to the dictionary."""
    nodes = dictionary.nodes
    pairs: list[tuple[int, str]] = []
    n = source.size()
    start = 0  # where the current phrase begins
    node = dictionary.root
    nodes.pointer("phrase", node)
    for i in range(n):
        ch = source.get(i)
        longer = node.child(ch)
        if longer is not None:
            node = longer  # the phrase so far, one character longer, is known: keep going
            nodes.pointer("phrase", node)
            source.range("phrase", start, i)
            continue
        # The longest known phrase followed by ch is new: send it as a pair and learn it.
        index = node.value
        output.set(INDEX, len(pairs), index)
        output.set_text(CHAR, len(pairs), ch)
        pairs.append((index, ch))
        dictionary.add(node, ch)
        source.range("encoded part", 0, i)
        if i > start:
            source.range("phrase", 0, -1)
        start = i + 1
        node = dictionary.root
        nodes.pointer("phrase", node)
    if node is not dictionary.root:
        # The input ended inside a phrase that is already known: send its number with no character.
        index = node.value
        output.set(INDEX, len(pairs), index)
        output.set_text(CHAR, len(pairs), NONE)
        pairs.append((index, ""))
        source.range("encoded part", 0, n - 1)
        source.range("phrase", 0, -1)
    nodes.drop("phrase")
    return pairs


def decompress(output: TracedGrid, pairs: list[tuple[int, str]], dictionary: Dictionary, decoded: TracedText, t: Tracer) -> str:
    """Rebuild the text from the pairs alone. Pair k teaches the decoder phrase k: phrase `index` plus the character."""
    nodes = dictionary.nodes
    dictionary.root.mark("visited")
    for k in range(len(pairs)):
        index = output.get(INDEX, k)
        output.get(CHAR, k)
        ch = pairs[k][1]  # the table shows the character; the pairs keep it
        nodes.pointer("pair", dictionary.by_index[index])
        decoded.append(dictionary.phrases[index] + ch)
        if ch != "":
            dictionary.by_index[k + 1].mark("visited")  # learned: phrase `index` followed by ch
    nodes.drop("pair")
    t.note(f"The decoder rebuilt the text and learned the same {len(dictionary.phrases) - 1} phrases")
    return decoded.to_string()


def run(input: dict, t: Tracer) -> None:
    text = input["text"]
    t.legend("visited", "Learned")
    source = t.text("input", text)
    dictionary = Dictionary(t)
    # At most one pair per character, so the output has room for as many pairs as the input has characters.
    output = t.table("output", ["index", "char"], [str(k + 1) for k in range(len(text))])
    pairs = compress(source, dictionary, output)
    t.note(f"{len(text)} characters became {len(pairs)} pairs")
    decoded = t.text("decoded", "")
    decompress(output, pairs, dictionary, decoded, t)
