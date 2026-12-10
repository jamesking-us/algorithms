"""Wildcard matching: does a pattern with ? (any one character) and * (any run of characters) match the whole text?

Two ways: a table of every prefix of the pattern against every prefix of the text, or one pass
with two pointers that backs up to the last * whenever the characters disagree.
"""

from algoviz import TracedGrid, TracedText, Tracer


def match_table(text: TracedText, pattern: TracedText, t: Tracer) -> bool:
    """Row i, column j of the table is 1 if the first i characters of the pattern match the first j of the text."""
    n = text.size()
    m = pattern.size()
    table = t.table("matches", [""] + list(pattern.to_string()), [""] + list(text.to_string()))
    table.set(0, 0, 1)  # the empty pattern matches the empty text
    for j in range(1, n + 1):
        table.set(0, j, 0)  # and nothing longer
    for i in range(1, m + 1):
        p = pattern.get(i - 1)
        for j in range(n + 1):
            if p == "*":
                # The * matches nothing (the row above), or one more character than it did to the left.
                above = table.get(i - 1, j)
                if above == 1:
                    value = 1
                elif j > 0:
                    value = table.get(i, j - 1)
                else:
                    value = 0
            elif j == 0:
                value = 0  # a ? or a letter needs a character
            elif p == "?" or text.equal(j - 1, pattern, i - 1):
                value = table.get(i - 1, j - 1)  # this character matches: the rest must match without it
            else:
                value = 0
            table.set(i, j, value)
    matched = table.value(m, n) == 1
    if matched:
        trace_back(table, pattern, text)
    else:
        table.mark(m, n, "rejected")
    return matched


def trace_back(table: TracedGrid, pattern: TracedText, text: TracedText) -> None:
    """Follow one way the pattern matches back from the corner, marking the cells it passes through."""
    i = pattern.size()
    j = text.size()
    table.mark(i, j, "path")
    while i > 0 or j > 0:
        if i > 0 and pattern.peek(i - 1) == "*":
            if j > 0 and table.value(i, j - 1) == 1:
                text.mark(j - 1, "visited")  # swallowed by the *
                j -= 1
            else:
                i -= 1
        else:
            text.mark(j - 1, "done")  # matched by a letter or a ?
            i -= 1
            j -= 1
        table.mark(i, j, "path")


def match_greedy(text: TracedText, pattern: TracedText, t: Tracer) -> bool:
    """Match characters left to right. On a mismatch, let the last * swallow one more character and retry after it."""
    n = text.size()
    m = pattern.size()
    i = 0  # the next character of the text
    j = 0  # the next character of the pattern
    star = -1  # where the last * seen in the pattern is, or -1
    star_from = 0  # where in the text that * begins
    resume = 0  # where in the text the pattern after the * starts: the * swallowed the characters between
    while i < n:
        text.pointer("i", i)
        pattern.pointer("j", j)
        p = pattern.get(j) if j < m else ""
        if p == "*":
            if resume > star_from:
                text.range("star span", 0, -1)  # the earlier * is settled
            star = j  # try the * on nothing first
            star_from = i
            resume = i
            pattern.pointer("star", star)
            j += 1
        elif p != "" and (p == "?" or text.equal(i, pattern, j)):
            i += 1
            j += 1
        elif star >= 0:
            # Back up: the last * swallows one more character, and the pattern after it starts again there.
            resume += 1
            text.range("star span", star_from, resume - 1)
            i = resume
            j = star + 1
        else:
            t.note(f"Text position {i} cannot be matched and there is no * to fall back on")
            break
    if i == n:
        while j < m and pattern.get(j) == "*":
            j += 1  # a * left at the end matches nothing
    text.pointer("i", -1)
    pattern.pointer("j", j if j < m else -1)
    return i == n and j == m


def run(input: dict, t: Tracer) -> None:
    text = t.text("text", input["text"])
    pattern = t.text("pattern", input["pattern"])
    if input["method"] == "table":
        t.legend("visited", "Swallowed by *")
        t.legend("done", "Matched")
        matched = match_table(text, pattern, t)
    else:
        matched = match_greedy(text, pattern, t)
    t.set("match", "yes" if matched else "no")
