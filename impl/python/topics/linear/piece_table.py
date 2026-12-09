"""Piece table: a document kept as a list of pieces, each a span of one of two buffers. The original
text is never changed and typed text is only ever appended to the add buffer, so an edit changes
the list of pieces and never moves the text."""

from algoviz import TracedNode, TracedText, Tracer

ORIGINAL = 0
ADD = 1


class PieceTable:
    """The document is the pieces read in order. A piece says which buffer, where in it, and how long.

    Each piece is a node in a linked list; its value is its length, and it shows the text it stands for.
    """

    def __init__(self, t: Tracer, text: str) -> None:
        self.t = t
        self.buffers: list[TracedText] = [t.text("original", text), t.text("add buffer", "")]
        self.list = t.nodes("pieces", "list")
        self.buffer_of: list[int] = []  # buffer_of[node.id]: which buffer the piece is a span of
        self.start_of: list[int] = []  # start_of[node.id]: where in that buffer it starts
        self.head: TracedNode | None = None
        self.shown = -1  # the buffer in which a piece's span is highlighted, or -1
        if len(text) > 0:
            self.head = self._piece(ORIGINAL, 0, len(text))
        self.list.pointer("head", self.head)

    def _piece(self, buffer: int, start: int, length: int) -> TracedNode:
        """A new piece: `length` characters of a buffer from `start`."""
        node = self.list.create(length)  # drawn as its length: a span of text does not fit a node
        self.buffer_of.append(buffer)
        self.start_of.append(start)
        node.note(("orig " if buffer == ORIGINAL else "add ") + str(start))
        return node

    def _show_span(self, node: TracedNode | None) -> None:
        """Highlight in its buffer the span a piece stands for, or no span if `node` is None."""
        buffer = -1 if node is None else self.buffer_of[node.id]
        if self.shown != -1 and self.shown != buffer:
            self.buffers[self.shown].range("piece", 0, -1)
        if node is not None:
            start = self.start_of[node.id]
            self.buffers[buffer].range("piece", start, start + node.peek() - 1)
        self.shown = buffer

    def _split_at(self, position: int) -> tuple[TracedNode | None, TracedNode | None]:
        """Make a piece boundary at `position` and return the pieces either side of it.

        Walk the list, skipping whole pieces. If the position falls inside a piece, replace that
        piece by two: the characters before the position and those from it on.
        """
        before: TracedNode | None = None
        node = self.head
        while node is not None:
            self.list.pointer("cur", node)
            self._show_span(node)
            length = node.value
            if position < length:
                break
            position -= length  # the whole piece comes before the position
            before = node
            node = node.next
        self.list.drop("cur")
        self._show_span(None)
        if node is None or position == 0:
            return before, node
        # The position is inside this piece: split it in two.
        buffer = self.buffer_of[node.id]
        start = self.start_of[node.id]
        left = self._piece(buffer, start, position)
        right = self._piece(buffer, start + position, node.peek() - position)
        left.next = right
        right.next = node.next
        self._link(before, left)
        self.list.free(node)
        return left, right

    def _link(self, before: TracedNode | None, node: TracedNode | None) -> None:
        """Make `node` follow `before`, or be the first piece if `before` is None."""
        if before is None:
            self.head = node
            self.list.pointer("head", node)
        else:
            before.next = node

    def insert(self, position: int, text: str) -> None:
        """Insert text before character `position`: append it to the add buffer and link in one new piece."""
        before, after = self._split_at(position)
        start = self.buffers[ADD].size()
        self.buffers[ADD].append(text)
        node = self._piece(ADD, start, len(text))
        node.next = after
        self._link(before, node)

    def delete(self, position: int, count: int) -> None:
        """Delete `count` characters from `position`: cut at both ends and unlink the pieces between."""
        _, last = self._split_at(position + count)
        before, node = self._split_at(position)
        self._link(before, last)
        while node is not last:
            following = node.next
            self.list.free(node)
            node = following

    def to_string(self) -> str:
        """The document, untraced: the pieces' text in order."""
        parts = []
        node = self.head
        while node is not None:
            start = self.start_of[node.id]
            parts.append(self.buffers[self.buffer_of[node.id]].to_string()[start : start + node.peek()])
            node = node.next
        return "".join(parts)


def run(input: dict, t: Tracer) -> None:
    table = PieceTable(t, input["text"])
    t.set("document", table.to_string())
    for operation in input["operations"]:
        if operation[0] == "insert":
            position, text = operation[1], operation[2]
            t.note(f'Insert "{text}" before character {position}')
            table.insert(position, text)
        else:
            position, count = operation[1], operation[2]
            t.note(f"Delete {count} characters from character {position}")
            table.delete(position, count)
        t.set("document", table.to_string())
