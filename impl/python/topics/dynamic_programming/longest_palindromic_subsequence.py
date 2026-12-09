"""Longest palindromic subsequence: fill a table of answers for every substring, shortest first."""

from algoviz import Tracer


def longest_palindromic_subsequence(s: str, t: Tracer) -> str:
    """Return a longest subsequence of s that reads the same forwards and backwards."""
    n = len(s)
    text = t.text("text", s)
    dp = t.table("dp", list(s), list(s))  # dp[i][j]: the longest palindromic subsequence of s[i..j]
    for i in range(n):
        dp.set(i, i, 1)  # one character is a palindrome on its own

    for length in range(2, n + 1):
        t.set("length", length)
        for i in range(n - length + 1):
            j = i + length - 1
            text.range("window", i, j)
            if text.equal(i, text, j):
                if length == 2:
                    dp.set(i, j, 2)  # two equal characters with nothing between them
                else:
                    inside = dp.get(i + 1, j - 1)
                    dp.set(i, j, inside + 2)  # the two ends wrap the best palindrome inside
            else:
                below = dp.get(i + 1, j)  # leave out the first character
                left = dp.get(i, j - 1)  # leave out the last character
                dp.set(i, j, max(below, left))
    text.range("window", 1, 0)
    if n == 0:
        return ""
    t.set("longest", dp.value(0, n - 1))

    # Walk back from the top right corner: matching ends are kept, other characters dropped.
    front = []
    middle = ""
    i, j = 0, n - 1
    while i <= j:
        if i == j:
            dp.mark(i, j, "path")
            text.mark(i, "path")
            middle = s[i]
            break
        if s[i] == s[j]:
            dp.mark(i, j, "path")
            text.mark(i, "path")
            text.mark(j, "path")
            front.append(s[i])
            i += 1
            j -= 1
        elif dp.value(i + 1, j) >= dp.value(i, j - 1):
            dp.mark(i, j, "visited")
            text.mark(i, "rejected")
            i += 1
        else:
            dp.mark(i, j, "visited")
            text.mark(j, "rejected")
            j -= 1
    answer = "".join(front) + middle + "".join(reversed(front))
    t.set("answer", answer)
    return answer


def run(input: dict, t: Tracer) -> None:
    longest_palindromic_subsequence(input["text"], t)
