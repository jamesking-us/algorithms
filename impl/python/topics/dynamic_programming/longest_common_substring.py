"""Longest common substring: the longest run of characters that appears, unbroken, in both strings."""

from algoviz import Tracer


def longest_common_substring(a: str, b: str, t: Tracer) -> str:
    """Return a longest string that is a substring of both a and b; the first found if several tie."""
    dp = t.table("dp", [""] + list(a), [""] + list(b))  # dp[i][j]: the longest common run ending at a[i-1] and b[j-1]
    for i in range(len(a) + 1):
        dp.set(i, 0, 0)  # an empty prefix ends no run
    for j in range(1, len(b) + 1):
        dp.set(0, j, 0)

    best, best_i, best_j = 0, 0, 0
    for i in range(1, len(a) + 1):
        for j in range(1, len(b) + 1):
            if a[i - 1] == b[j - 1]:
                diagonal = dp.get(i - 1, j - 1)
                dp.set(i, j, diagonal + 1)  # the run ending one step back grows by this character
                if diagonal + 1 > best:
                    if best > 0:
                        dp.mark(best_i, best_j, "idle")
                    best, best_i, best_j = diagonal + 1, i, j
                    dp.mark(i, j, "target")
                    t.set("longest", best)
            else:
                dp.set(i, j, 0)  # a mismatch breaks every run here

    if best == 0:
        t.note("The strings share no character, so the longest common substring is empty")
    # The run is the diagonal that ends at the best cell.
    for k in range(best):
        dp.mark(best_i - k, best_j - k, "path")
    answer = a[best_i - best : best_i]
    t.set("answer", answer)
    return answer


def run(input: dict, t: Tracer) -> None:
    longest_common_substring(input["a"], input["b"], t)
