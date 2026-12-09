"""Longest common subsequence: fill a table of answers for every pair of prefixes."""

from algoviz import Tracer


def longest_common_subsequence(a: str, b: str, t: Tracer) -> str:
    """Return a longest string that is a subsequence of both a and b."""
    dp = t.table("dp", [""] + list(a), [""] + list(b))
    for i in range(len(a) + 1):
        dp.set(i, 0, 0)  # an empty prefix shares nothing
    for j in range(1, len(b) + 1):
        dp.set(0, j, 0)

    for i in range(1, len(a) + 1):
        for j in range(1, len(b) + 1):
            if a[i - 1] == b[j - 1]:
                diagonal = dp.get(i - 1, j - 1)
                dp.set(i, j, diagonal + 1)
            else:
                above = dp.get(i - 1, j)
                left = dp.get(i, j - 1)
                dp.set(i, j, max(above, left))

    # Walk back from the corner to read off one answer.
    result = []
    i, j = len(a), len(b)
    while i > 0 and j > 0:
        if a[i - 1] == b[j - 1]:
            dp.mark(i, j, "path")
            result.append(a[i - 1])
            i -= 1
            j -= 1
        elif dp.value(i - 1, j) >= dp.value(i, j - 1):
            dp.mark(i, j, "visited")
            i -= 1
        else:
            dp.mark(i, j, "visited")
            j -= 1
    result.reverse()
    answer = "".join(result)
    t.set("answer", answer)
    return answer


def run(input: dict, t: Tracer) -> None:
    longest_common_subsequence(input["a"], input["b"], t)
