"""Shortest common supersequence: the shortest string that contains two strings as subsequences."""

from algoviz import Tracer


def shortest_common_supersequence(a: str, b: str, t: Tracer) -> str:
    """Return a shortest string that has both a and b as subsequences.

    Characters the two share in a longest common subsequence are written once; every other
    character is written on its own. So the answer is len(a) + len(b) - LCS characters long."""
    n, m = len(a), len(b)
    # lcs[i][j]: the longest common subsequence of the suffixes a[i:] and b[j:]. The last row and
    # column stand for an empty suffix.
    lcs = t.table("lcs", list(a) + [""], list(b) + [""])
    for i in range(n + 1):
        lcs.set(i, m, 0)
    for j in range(m):
        lcs.set(n, j, 0)
    for i in range(n - 1, -1, -1):
        for j in range(m - 1, -1, -1):
            if a[i] == b[j]:
                diagonal = lcs.get(i + 1, j + 1)
                lcs.set(i, j, diagonal + 1)
            else:
                below = lcs.get(i + 1, j)
                right = lcs.get(i, j + 1)
                lcs.set(i, j, max(below, right))
    t.set("lcs", lcs.value(0, 0))

    # Walk forward from the top-left corner, writing the supersequence as we go.
    first = t.text("a", a)
    second = t.text("b", b)
    out = t.text("result", "")
    i, j = 0, 0
    while i < n or j < m:
        lcs.mark(i, j, "path")
        if i < n and j < m and a[i] == b[j]:
            out.append(a[i])  # a shared character, written once for both
            out.mark(out.size() - 1, "path")
            first.mark(i, "path")
            second.mark(j, "path")
            i += 1
            j += 1
        elif j == m or (i < n and lcs.value(i + 1, j) >= lcs.value(i, j + 1)):
            out.append(a[i])  # a[i] is not in the common part that is left: write it alone
            first.mark(i, "visited")
            i += 1
        else:
            out.append(b[j])
            second.mark(j, "visited")
            j += 1
    lcs.mark(n, m, "path")
    t.set("length", out.size())
    return out.to_string()


def run(input: dict, t: Tracer) -> None:
    shortest_common_supersequence(input["a"], input["b"], t)
