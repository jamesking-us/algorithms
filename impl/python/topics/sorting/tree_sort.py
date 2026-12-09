"""Tree sort: insert every value into a binary search tree, then read the tree back in order."""

from algoviz import TracedArray, TracedNode, TracedNodes, Tracer


def tree_sort(a: TracedArray, t: Tracer) -> None:
    nodes = t.nodes("tree", layout="tree")
    t.note("Insert each value into a binary search tree: smaller to the left, equal or larger to the right")
    root = None
    for i in range(a.size()):
        a.pointer("next", i)
        value = a.get(i)
        root = insert(nodes, root, value)
        a.mark(i, "visited")
    a.pointer("next", -1)
    t.note("Walk the tree in order (left subtree, node, right subtree) and write each value back")
    write_in_order(a, nodes, root, 0)
    if root is not None:
        nodes.drop("cur")


def insert(nodes: TracedNodes, root: TracedNode | None, value: int) -> TracedNode:
    """Add value below root, as a new leaf. Equal values go right, so the sort is stable. Returns the root."""
    if root is None:
        root = nodes.create(value)
        nodes.pointer("root", root)
        return root
    cur = root
    while True:
        nodes.pointer("cur", cur)
        if value < cur.value:
            if cur.left is None:
                cur.left = nodes.create(value)
                break
            cur = cur.left
        else:
            if cur.right is None:
                cur.right = nodes.create(value)
                break
            cur = cur.right
    nodes.drop("cur")
    return root


def write_in_order(a: TracedArray, nodes: TracedNodes, node: TracedNode | None, k: int) -> int:
    """Write the subtree's values into a from position k, smallest first. Returns the next free position."""
    if node is None:
        return k
    k = write_in_order(a, nodes, node.left, k)
    nodes.pointer("cur", node)
    value = node.value
    a.set(k, value)
    a.mark(k, "done")
    node.mark("done")
    return write_in_order(a, nodes, node.right, k + 1)


def run(input: dict, t: Tracer) -> None:
    tree_sort(t.array("a", input["values"]), t)
