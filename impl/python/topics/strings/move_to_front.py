"""Move-to-front coding: replace each character by its place in a list of symbols, then move it to the front."""

from algoviz import TracedNode, TracedNodes, TracedText, Tracer


def symbol_list(alphabet: str, symbols: TracedNodes) -> TracedNode:
    """A linked list of the symbols in the given order. Returns its head."""
    head = symbols.create(ord(alphabet[0]), alphabet[0])
    last = head
    for ch in alphabet[1:]:
        node = symbols.create(ord(ch), ch)
        last.next = node
        last = node
    symbols.pointer("head", head)
    return head


def to_front(symbols: TracedNodes, head: TracedNode, before: TracedNode | None, node: TracedNode) -> TracedNode:
    """Unlink `node`, which follows `before`, and link it in at the front. Returns the new head."""
    if before is None:
        return head  # it is the head already
    before.next = node.next
    node.next = head
    symbols.pointer("head", node)
    return node


def encode(source: TracedText, symbols: TracedNodes, head: TracedNode, output: TracedText) -> TracedNode:
    """Write the place of each character in the list, which changes as it goes. Returns the list's final head.

    The places are written as digits, so the list may hold at most ten symbols.
    """
    for i in range(source.size()):
        ch = source.get(i)
        before = None
        node = head
        index = 0
        symbols.pointer("cur", node)
        while node.value != ord(ch):  # walk down the list until the character is found
            before = node
            node = node.next
            index += 1
            symbols.pointer("cur", node)
        output.append(str(index))
        head = to_front(symbols, head, before, node)
        source.mark(i, "done")
    symbols.drop("cur")
    return head


def decode(output: TracedText, symbols: TracedNodes, head: TracedNode, decoded: TracedText) -> str:
    """Undo the coding with a list that starts the same way and makes exactly the same moves."""
    for k in range(output.size()):
        index = int(output.get(k))
        before = None
        node = head
        symbols.pointer("cur", node)
        for _ in range(index):
            before = node
            node = node.next
            symbols.pointer("cur", node)
        decoded.append(chr(node.value))
        head = to_front(symbols, head, before, node)
    symbols.drop("cur")
    return decoded.to_string()


def release(symbols: TracedNodes, head: TracedNode) -> None:
    """Free every node of the list."""
    symbols.drop("head")
    node: TracedNode | None = head
    while node is not None:
        after = node.next
        symbols.free(node)
        node = after


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Encoded")
    source = t.text("input", input["text"])
    output = t.text("output", "")
    output.align(source, 0)
    alphabet = "".join(sorted(set(input["text"])))  # a real coder starts with all 256 byte values
    symbols = t.nodes("symbols", "list")
    head = encode(source, symbols, symbol_list(alphabet, symbols), output)
    zeros = output.to_string().count("0")
    t.note(f"Zeros, each the same character as the one before: {zeros} of {output.size()}")
    release(symbols, head)
    t.note("The decoder starts from the same list as the encoder did")
    decoded = t.text("decoded", "")
    decode(output, symbols, symbol_list(alphabet, symbols), decoded)
    t.note(f"Making the same moves, the decoder got back {decoded.to_string()}")
