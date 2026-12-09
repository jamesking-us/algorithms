"""Boyer-Moore-Horspool: compare from the pattern's right end, and let one text character say how far to slide."""

from algoviz import TracedGrid, TracedText, Tracer


def distinct_characters(pattern: TracedText) -> str:
    """The characters of the pattern, each once, in order of first appearance."""
    seen = ""
    for k in range(pattern.size()):
        if pattern.peek(k) not in seen:
            seen += pattern.peek(k)
    return seen


def column_of(alphabet: str, ch: str) -> int:
    """The table column for a character: its own, or the last one if the pattern does not contain it."""
    index = alphabet.find(ch)
    return index if index >= 0 else len(alphabet)


def shift_table(pattern: TracedText, alphabet: str, t: Tracer) -> TracedGrid:
    """How far the pattern may slide when a given character of the text is under its last position.

    A character that occurs in the pattern, not counting the pattern's last position, slides
    the pattern until its rightmost such occurrence is under that text character. Any other
    character lets the pattern slide past it: the whole length.
    """
    m = pattern.size()
    shift = t.table("shift", ["shift"], list(alphabet) + ["other"])
    for column in range(len(alphabet) + 1):
        shift.set(0, column, m)
    for k in range(m - 1):
        ch = pattern.get(k)
        shift.set(0, column_of(alphabet, ch), m - 1 - k)  # a later occurrence overwrites an earlier one
    return shift


def find_all(text: TracedText, pattern: TracedText, alphabet: str, shift: TracedGrid, t: Tracer) -> list[int]:
    """Every position of the text at which the pattern occurs."""
    n = text.size()
    m = pattern.size()
    found: list[int] = []
    start = 0
    while start + m <= n:
        pattern.align(text, start)
        k = m - 1
        while k >= 0 and text.equal(start + k, pattern, k):  # right to left
            k -= 1
        if k < 0:
            found.append(start)
            for i in range(start, start + m):
                text.mark(i, "done")
            t.set("matches", ", ".join(str(position) for position in found))
        last = text.get(start + m - 1)  # the text character under the pattern's last position
        start += shift.get(0, column_of(alphabet, last))
    return found


def run(input: dict, t: Tracer) -> None:
    text = t.text("text", input["text"])
    pattern = t.text("pattern", input["pattern"])
    alphabet = distinct_characters(pattern)
    shift = shift_table(pattern, alphabet, t)
    found = find_all(text, pattern, alphabet, shift, t)
    if not found:
        t.note("The pattern does not occur in the text")
