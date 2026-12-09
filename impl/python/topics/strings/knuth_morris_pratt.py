"""Knuth-Morris-Pratt: find a pattern without ever moving backwards in the text."""

from algoviz import TracedGrid, TracedText, Tracer


def failure_function(pattern: TracedText, t: Tracer) -> TracedGrid:
    """For every prefix of the pattern, the length of its longest border.

    A border of a string is a proper prefix of it that is also a suffix of it: ABAB has the
    border AB. Entry k of the table is about the prefix that ends at pattern[k].
    """
    m = pattern.size()
    failure = t.table("failure", ["border"], list(pattern.to_string()))
    failure.set(0, 0, 0)  # one character has no proper prefix
    length = 0  # the border of pattern[0..k-1] that pattern[k] may extend
    k = 1
    while k < m:
        if pattern.equal(k, pattern, length):
            length += 1
            failure.set(0, k, length)
            k += 1
            pattern.range("prefix", 0, length - 1)
            pattern.range("suffix", k - length, k - 1)
        elif length > 0:
            length = failure.get(0, length - 1)  # try the next shorter border
            pattern.range("prefix", 0, length - 1)
            pattern.range("suffix", k - length, k - 1)
        else:
            failure.set(0, k, 0)
            k += 1
    if length > 0:
        pattern.range("prefix", 0, -1)
        pattern.range("suffix", 0, -1)
    return failure


def find_all(text: TracedText, pattern: TracedText, failure: TracedGrid, t: Tracer) -> list[int]:
    """Every position of the text at which the pattern occurs."""
    n = text.size()
    m = pattern.size()
    found: list[int] = []
    i = 0  # the next character of the text to look at; it never moves back
    j = 0  # how many characters of the pattern match the text just before i
    text.pointer("i", i)
    pattern.pointer("j", j)
    while n - i >= m - j:  # the rest of the pattern still fits in the rest of the text
        pattern.align(text, i - j)
        while j < m and text.equal(i, pattern, j):
            i += 1
            j += 1
            text.pointer("i", i)
            pattern.pointer("j", j)
        if j == m:
            found.append(i - m)
            for position in range(i - m, i):
                text.mark(position, "done")
            t.set("matches", ", ".join(str(position) for position in found))
        if j > 0:
            j = failure.get(0, j - 1)  # what matched ends with a border: keep that much
            pattern.pointer("j", j)
        else:
            i += 1  # not even the first character matched
            text.pointer("i", i)
    return found


def run(input: dict, t: Tracer) -> None:
    text = t.text("text", input["text"])
    pattern = t.text("pattern", input["pattern"])
    failure = failure_function(pattern, t)
    found = find_all(text, pattern, failure, t)
    if not found:
        t.note("The pattern does not occur in the text")
