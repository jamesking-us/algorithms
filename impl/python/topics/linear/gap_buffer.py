"""Gap buffer: the text of an editor in one array with a gap of free slots at the cursor. Typing
fills the gap, deleting widens it, and moving the cursor carries characters across it."""

from algoviz import Tracer


class GapBuffer:
    """Characters in slots[0..gap_start-1] come before the cursor, those in slots[gap_end..] after it.

    The slots between are the gap, free for typing. Each slot holds one character, stored as its
    character code and shown as the character.
    """

    def __init__(self, t: Tracer, capacity: int, text: str) -> None:
        self.t = t
        self.slots = t.buckets("buffer", capacity)
        self.gap_start = len(text)  # the cursor: the first free slot
        self.gap_end = capacity  # one past the last free slot
        for i in range(len(text)):
            self.slots.put(i, ord(text[i]), label=text[i])
        for i in range(self.gap_start, self.gap_end):
            self.slots.mark(i, "frontier")
        self.show()

    def insert(self, ch: str) -> None:
        """Type one character at the cursor: it fills the first slot of the gap."""
        if self.gap_start == self.gap_end:
            self.grow()
        self.slots.put(self.gap_start, ord(ch), label=ch)
        self.slots.mark(self.gap_start, "idle")
        self.gap_start += 1

    def backspace(self) -> None:
        """Delete the character before the cursor: its slot joins the gap. Nothing is moved."""
        if self.gap_start == 0:
            return
        self.gap_start -= 1
        self.slots.remove(self.gap_start, 0)
        self.slots.mark(self.gap_start, "frontier")

    def move_to(self, position: int) -> None:
        """Put the cursor before character `position`, carrying each character it passes across the gap."""
        while self.gap_start > position:
            # Left: the character before the gap moves to the far end of the gap.
            self.gap_start -= 1
            self.gap_end -= 1
            code = self.slots.peek_key(self.gap_start, 0)
            self.slots.remove(self.gap_start, 0)
            self.slots.put(self.gap_end, code, label=chr(code))
            self.slots.mark(self.gap_end, "idle")
            self.slots.mark(self.gap_start, "frontier")
        while self.gap_start < position:
            # Right: the character after the gap moves to its near end.
            code = self.slots.peek_key(self.gap_end, 0)
            self.slots.remove(self.gap_end, 0)
            self.slots.put(self.gap_start, code, label=chr(code))
            self.slots.mark(self.gap_start, "idle")
            self.slots.mark(self.gap_end, "frontier")
            self.gap_start += 1
            self.gap_end += 1

    def grow(self) -> None:
        """The gap is used up: move to an array twice the size, with the new gap at the cursor."""
        capacity = self.slots.count()
        before = [self.slots.peek_key(i, 0) for i in range(self.gap_start)]
        after = [self.slots.peek_key(i, 0) for i in range(self.gap_end, capacity)]
        self.t.note(f"The gap is used up: copy the text into {2 * capacity} slots")
        capacity *= 2
        self.slots.resize(capacity)
        for i in range(len(before)):
            self.slots.put(i, before[i], label=chr(before[i]))
        self.gap_end = capacity - len(after)
        for i in range(len(after)):
            self.slots.put(self.gap_end + i, after[i], label=chr(after[i]))
        for i in range(self.gap_start, self.gap_end):
            self.slots.mark(i, "frontier")

    def length(self) -> int:
        """The number of characters in the text."""
        return self.slots.count() - (self.gap_end - self.gap_start)

    def to_string(self) -> str:
        """The text, untraced."""
        codes = [self.slots.peek_key(i, 0) for i in range(self.gap_start)]
        codes += [self.slots.peek_key(i, 0) for i in range(self.gap_end, self.slots.count())]
        return "".join(chr(code) for code in codes)

    def show(self) -> None:
        """Show the text with a bar at the cursor, and where the gap is."""
        text = self.to_string()
        self.t.set("text", text[: self.gap_start] + "|" + text[self.gap_start :])
        self.t.set("gap", f"{self.gap_start}..{self.gap_end - 1}" if self.gap_start < self.gap_end else "none")


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Gap")
    buffer = GapBuffer(t, input["capacity"], input["text"])
    for operation in input["operations"]:
        name = operation[0]
        if name == "insert":
            for ch in operation[1]:
                buffer.insert(ch)
        elif name == "backspace":
            for _ in range(operation[1]):
                buffer.backspace()
        elif name == "move":
            buffer.move_to(min(operation[1], buffer.length()))
        buffer.show()
