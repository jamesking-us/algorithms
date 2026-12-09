"""Burrows-Wheeler transform: sort the rotations of a text and keep the last column; undo it with the LF mapping."""

from algoviz import TracedGrid, TracedNode, TracedNodes, TracedText, Tracer

SENTINEL = "$"  # ends the text; sorts before every letter and occurs nowhere else
COUNT, NEXT = 0, 1  # the rows of the table of counts


def rotation_less(text: TracedText, a: int, b: int) -> bool:
    """Does the rotation that starts at a sort before the one that starts at b?

    The two are compared character by character, wrapping around the end of the text.
    The sentinel occurs once, so two different rotations always differ somewhere.
    """
    n = text.size()
    for k in range(n):
        if not text.equal((a + k) % n, text, (b + k) % n):
            return text.peek((a + k) % n) < text.peek((b + k) % n)
    return False


def sort_rotations(text: TracedText, t: Tracer) -> TracedGrid:
    """The start of every rotation, in sorted order of the rotations: an insertion sort."""
    n = text.size()
    order = t.table("order", ["start"], [str(j) for j in range(n)])
    for j in range(n):
        order.set(0, j, j)
    for i in range(1, n):
        start = order.get(0, i)
        j = i - 1
        while j >= 0:
            other = order.get(0, j)
            if not rotation_less(text, start, other):
                break
            order.set(0, j + 1, other)  # the larger rotation moves one place right
            j -= 1
        order.set(0, j + 1, start)
    return order


def transform(text: TracedText, order: TracedGrid, t: Tracer) -> TracedText:
    """Write out the sorted rotations, one row each, and read their last characters."""
    n = text.size()
    s = text.to_string()
    rows: list[TracedText] = []
    for j in range(n):
        start = order.get(0, j)
        row = t.text(f"row {j}", s[start:] + s[:start])
        row.align(text, 0)
        rows.append(row)
    last = t.text("last", "")
    for j in range(n):
        ch = rows[j].get(n - 1)
        rows[j].mark(n - 1, "done")
        last.append(ch)
    return last


def lf_mapping(last: TracedText, t: Tracer) -> TracedGrid:
    """LF[j] is the row whose rotation is row j's rotation turned one step right.

    That rotation starts with row j's last character. Rows that start with the same
    character keep the order of the rows they come from, so LF[j] is where that
    character's block of rows starts, plus the number of the same character above
    row j in the last column: a counting sort of the last column.
    """
    n = last.size()
    alphabet = sorted(set(last.to_string()))
    counts = t.table("counts", ["count", "next"], alphabet)
    for j in range(n):
        column = alphabet.index(last.get(j))
        counts.set(COUNT, column, counts.value(COUNT, column) + 1)
    above = 0  # rows that start with a smaller character
    for column in range(len(alphabet)):
        counts.set(NEXT, column, above)
        above += counts.get(COUNT, column)
    lf = t.table("lf", ["LF"], [str(j) for j in range(n)])
    for j in range(n):
        column = alphabet.index(last.get(j))
        row = counts.get(NEXT, column)
        lf.set(0, j, row)
        counts.set(NEXT, column, row + 1)
    return lf


def inverse(last: TracedText, lf: TracedGrid, t: Tracer) -> str:
    """Rebuild the text from its last character backwards.

    Row 0 starts with the sentinel, so its last character is the last letter of the text.
    LF leads to the row that starts with that letter, whose last character comes before it.
    """
    n = last.size()
    decoded = t.nodes("decoded", "list")
    head: TracedNode | None = None
    row = 0
    for _ in range(n - 1):
        last.pointer("row", row)
        ch = last.get(row)
        node = decoded.create(ord(ch), ch)
        if head is not None:
            node.next = head  # each character goes in front of those after it
        head = node
        row = lf.get(0, row)
    last.pointer("row", -1)
    return spelled(head)


def spelled(head: TracedNode | None) -> str:
    """The characters of a list, untraced."""
    out = ""
    while head is not None:
        out += chr(head.peek())
        head = head.next
    return out


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Last column")
    text = t.text("text", input["text"])
    text.append(SENTINEL)
    order = sort_rotations(text, t)
    last = transform(text, order, t)
    t.note(f"The transform is {last.to_string()}: only this is stored")
    lf = lf_mapping(last, t)
    decoded = inverse(last, lf, t)
    t.note(f"Following LF from row 0 spelled the text from its end: {decoded}")
