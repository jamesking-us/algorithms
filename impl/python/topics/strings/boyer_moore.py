"""Boyer-Moore: compare from the pattern's right end, then slide by the larger of two rules, bad character and good suffix."""

from algoviz import TracedGrid, TracedText, Tracer

SUFFIX, SHIFT = 0, 1  # the rows of the good-suffix table: one column for each position of the pattern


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


def bad_character_table(pattern: TracedText, alphabet: str, t: Tracer) -> TracedGrid:
    """Where each character occurs last in the pattern; -1 for a character it does not contain."""
    last = t.table("last", ["last"], list(alphabet) + ["other"])
    last.set(0, len(alphabet), -1)
    for k in range(pattern.size()):
        ch = pattern.get(k)
        last.set(0, column_of(alphabet, ch), k)  # a later occurrence overwrites an earlier one
    return last


def good_suffix_table(pattern: TracedText, t: Tracer) -> TracedGrid:
    """How far the pattern may slide when the comparison fails at position j, after the part right of j matched.

    Row `suffix` holds, for each position i, the length of the longest stretch ending at i
    that is also a suffix of the pattern. Row `shift` is worked out from it.
    """
    m = pattern.size()
    table = t.table("good suffix", ["suffix", "shift"], list(pattern.to_string()))
    table.set(SUFFIX, m - 1, m)
    for i in range(m - 2, -1, -1):
        length = 0  # compared directly; it can be done in linear time, as for the Z algorithm
        while length <= i and pattern.equal(i - length, pattern, m - 1 - length):
            length += 1
        table.set(SUFFIX, i, length)

    # No other copy of the matched part: slide until the longest prefix of the pattern that is
    # also a suffix of it (a border) lines up with the end of the matched part, or past it all.
    j = 0
    for border in range(m - 1, -1, -1):
        if border == 0 or table.get(SUFFIX, border - 1) == border:
            while j < m - border:  # the matched part, m - 1 - j characters, is at least as long as the border
                table.set(SHIFT, j, m - border)
                j += 1

    # Another copy of the matched suffix ends at i: slide it under the text that matched.
    # Copies nearer the end come later and give smaller shifts, so they win.
    for i in range(m - 1):
        length = table.get(SUFFIX, i)
        table.set(SHIFT, m - 1 - length, m - 1 - i)
    return table


def find_all(
    text: TracedText, pattern: TracedText, alphabet: str, last: TracedGrid, good: TracedGrid, t: Tracer
) -> list[int]:
    """Every position of the text at which the pattern occurs."""
    n = text.size()
    m = pattern.size()
    found: list[int] = []
    start = 0
    while start + m <= n:
        pattern.align(text, start)
        j = m - 1
        while j >= 0 and text.equal(start + j, pattern, j):  # right to left
            j -= 1
        if j < 0:
            found.append(start)
            for i in range(start, start + m):
                text.mark(i, "done")
            t.set("matches", ", ".join(str(position) for position in found))
            start += good.get(SHIFT, 0)
            continue
        # The text character that failed: line it up with its last occurrence in the pattern.
        ch = text.get(start + j)
        bad_shift = j - last.get(0, column_of(alphabet, ch))  # zero or negative if that occurrence is to the right
        good_shift = good.get(SHIFT, j)
        t.set("bad character", bad_shift)
        t.set("good suffix", good_shift)
        start += max(bad_shift, good_shift)
    return found


def run(input: dict, t: Tracer) -> None:
    text = t.text("text", input["text"])
    pattern = t.text("pattern", input["pattern"])
    alphabet = distinct_characters(pattern)
    last = bad_character_table(pattern, alphabet, t)
    good = good_suffix_table(pattern, t)
    found = find_all(text, pattern, alphabet, last, good, t)
    if not found:
        t.note("The pattern does not occur in the text")
