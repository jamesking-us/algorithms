"""Needleman-Wunsch: the best global alignment of two strings under match, mismatch and gap scores."""

from algoviz import Tracer

GAP = "-"


def pair(x: str, y: str, match: int, mismatch: int) -> int:
    """The score of a column that holds the characters x and y."""
    return match if x == y else mismatch


def needleman_wunsch(a: str, b: str, match: int, mismatch: int, gap: int, t: Tracer) -> tuple[str, str]:
    """Line up all of a with all of b for the highest score. Return both, padded with "-" at the gaps.

    A column of two equal characters scores `match`, two different ones `mismatch`, and a
    character against a gap scores `gap` (usually negative)."""
    n, m = len(a), len(b)
    score = t.table("score", [""] + list(a), [""] + list(b))
    for i in range(n + 1):
        score.set(i, 0, i * gap)  # the first i characters of a, all against gaps
    for j in range(1, m + 1):
        score.set(0, j, j * gap)

    for i in range(1, n + 1):
        for j in range(1, m + 1):
            column = pair(a[i - 1], b[j - 1], match, mismatch)
            diagonal = score.get(i - 1, j - 1)  # a[i - 1] against b[j - 1]
            above = score.get(i - 1, j)  # a[i - 1] against a gap
            left = score.get(i, j - 1)  # b[j - 1] against a gap
            score.set(i, j, max(diagonal + column, above + gap, left + gap))
    t.set("score", score.value(n, m))

    # Walk back from the corner, each time to a neighbour the score came from.
    top: list[str] = []
    bottom: list[str] = []
    i, j = n, m
    score.mark(i, j, "path")
    while i > 0 or j > 0:
        here = score.value(i, j)
        if i > 0 and j > 0 and here == score.value(i - 1, j - 1) + pair(a[i - 1], b[j - 1], match, mismatch):
            top.append(a[i - 1])
            bottom.append(b[j - 1])
            i -= 1
            j -= 1
        elif i > 0 and here == score.value(i - 1, j) + gap:
            top.append(a[i - 1])
            bottom.append(GAP)
            i -= 1
        else:
            top.append(GAP)
            bottom.append(b[j - 1])
            j -= 1
        score.mark(i, j, "path")
    top.reverse()
    bottom.reverse()

    # Show the alignment, one string above the other.
    upper = t.text("aligned a", "".join(top))
    lower = t.text("aligned b", "".join(bottom))
    lower.align(upper, 0)
    for k in range(len(top)):
        if top[k] == bottom[k]:
            upper.mark(k, "done")
            lower.mark(k, "done")
        elif top[k] != GAP and bottom[k] != GAP:
            upper.mark(k, "rejected")
            lower.mark(k, "rejected")
    return "".join(top), "".join(bottom)


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Match")
    t.legend("rejected", "Mismatch")
    needleman_wunsch(input["a"], input["b"], input["match"], input["mismatch"], input["gap"], t)
