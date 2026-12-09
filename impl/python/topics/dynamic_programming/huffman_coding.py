"""Huffman coding: give frequent symbols short codes by joining the two lightest trees until one is left."""

from algoviz import TracedNode, TracedNodes, Tracer


def build_tree(symbols: str, frequencies: list[int], forest: TracedNodes, t: Tracer) -> TracedNode:
    """Join the trees of a forest, two at a time, into one Huffman tree and return its root.

    Every symbol starts as a tree of one leaf that weighs its frequency. There must be at least one symbol.
    """
    made: list[TracedNode] = []  # every node by its number, which is the order of creation
    pending = t.priority_queue("pending")  # node numbers, lightest tree first; ties go to the older node
    for k in range(len(symbols)):
        leaf = forest.create(frequencies[k], symbols[k])
        leaf.note(str(frequencies[k]))
        made.append(leaf)
        pending.push(leaf.id, frequencies[k])

    while pending.size() > 1:
        first = made[pending.pop()]
        lighter = first.value
        second = made[pending.pop()]
        heavier = second.value
        parent = forest.create(lighter + heavier)  # the two lightest trees become one
        parent.left = first
        parent.right = second
        made.append(parent)
        pending.push(parent.id, lighter + heavier)
    root = made[pending.pop()]
    forest.pointer("root", root)
    return root


def assign_codes(node: TracedNode, code: str, codes: dict[str, str], symbols: str) -> None:
    """Read the codes off the tree: a step to the left is a 0, a step to the right is a 1."""
    if node.left is None:  # a leaf: the path that led here is its symbol's code
        code = code or "0"  # a lone symbol still needs one bit
        codes[symbols[node.id]] = code
        node.note(code)
        node.mark("done")
        return
    assign_codes(node.left, code + "0", codes, symbols)
    assign_codes(node.right, code + "1", codes, symbols)


def huffman(symbols: str, frequencies: list[int], message: str, t: Tracer) -> tuple[dict[str, str], str]:
    """Return the code of every symbol and the message written in those codes.

    The message may use only the given symbols."""
    forest = t.nodes("tree", "tree")
    root = build_tree(symbols, frequencies, forest, t)
    codes: dict[str, str] = {}
    assign_codes(root, "", codes, symbols)

    total = 0  # the bits needed for a text in which every symbol appears as often as its frequency says
    fixed = 0  # the same text with a code of equal length for every symbol
    width = 1
    while (1 << width) < len(symbols):
        width += 1
    for k in range(len(symbols)):
        total += frequencies[k] * len(codes[symbols[k]])
        fixed += frequencies[k] * width
    t.set("bits", total)
    t.set("fixed-length bits", fixed)

    text = t.text("text", message)
    code = t.text("code", "")
    for i in range(text.size()):
        symbol = text.get(i)
        code.append(codes[symbol])
    return codes, code.to_string()


def run(input: dict, t: Tracer) -> None:
    huffman(input["symbols"], input["frequencies"], input["message"], t)
