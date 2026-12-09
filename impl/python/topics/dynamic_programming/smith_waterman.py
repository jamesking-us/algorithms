"""Smith-Waterman: the best local alignment, the pair of stretches of two strings that line up best."""

from algoviz import Tracer

GAP = "-"


def pair(x: str, y: str, match: int, mismatch: int) -> int:
    """The score of a column that holds the characters x and y."""
    return match if x == y else mismatch


def smith_waterman(a: str, b: str, match: int, mismatch: int, gap: int, t: Tracer) -> tuple[str, str]:
    """Find a stretch of a and a stretch of b that line up for the highest score. Return both,
    padded with "-" at the gaps; both are empty if no column scores above zero.

    A column of two equal characters scores `match` (positive), two different ones `mismatch`,
    and a character against a gap scores `gap` (both negative)."""
    n, m = len(a), len(b)
    score = t.table("score", [""] + list(a), [""] + list(b))
    for i in range(n + 1):
        score.set(i, 0, 0)  # an alignment may start anywhere, so nothing comes before it
    for j in range(1, m + 1):
        score.set(0, j, 0)

    best, best_i, best_j = 0, 0, 0
    t.set("best", best)  # an empty alignment scores zero
    for i in range(1, n + 1):
        for j in range(1, m + 1):
            column = pair(a[i - 1], b[j - 1], match, mismatch)
            diagonal = score.get(i - 1, j - 1)
            above = score.get(i - 1, j)
            left = score.get(i, j - 1)
            here = max(0, diagonal + column, above + gap, left + gap)  # 0: start afresh after this cell
            score.set(i, j, here)
            if here > best:
                if best > 0:
                    score.mark(best_i, best_j, "idle")
                best, best_i, best_j = here, i, j
                score.mark(i, j, "target")
                t.set("best", best)

    # Walk back from the best cell until the score falls to zero: that is where the alignment starts.
    top: list[str] = []
    bottom: list[str] = []
    i, j = best_i, best_j
    while score.value(i, j) > 0:
        score.mark(i, j, "path")
        here = score.value(i, j)
        if here == score.value(i - 1, j - 1) + pair(a[i - 1], b[j - 1], match, mismatch):
            top.append(a[i - 1])
            bottom.append(b[j - 1])
            i -= 1
            j -= 1
        elif here == score.value(i - 1, j) + gap:
            top.append(a[i - 1])
            bottom.append(GAP)
            i -= 1
        else:
            top.append(GAP)
            bottom.append(b[j - 1])
            j -= 1
    top.reverse()
    bottom.reverse()

    # Show the alignment, one stretch above the other.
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
    smith_waterman(input["a"], input["b"], input["match"], input["mismatch"], input["gap"], t)
