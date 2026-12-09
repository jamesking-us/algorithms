"""Naive pattern matching: try the pattern at every position of the text, one after another."""

from algoviz import TracedText, Tracer


def find_all(text: TracedText, pattern: TracedText, t: Tracer) -> list[int]:
    """Every position of the text at which the pattern occurs."""
    n = text.size()
    m = pattern.size()
    found: list[int] = []
    for start in range(n - m + 1):
        pattern.align(text, start)
        matched = 0
        while matched < m and text.equal(start + matched, pattern, matched):
            matched += 1
        if matched == m:
            found.append(start)
            for i in range(start, start + m):
                text.mark(i, "done")
            t.set("matches", ", ".join(str(position) for position in found))
    return found


def run(input: dict, t: Tracer) -> None:
    text = t.text("text", input["text"])
    pattern = t.text("pattern", input["pattern"])
    found = find_all(text, pattern, t)
    if not found:
        t.note("The pattern does not occur in the text")
