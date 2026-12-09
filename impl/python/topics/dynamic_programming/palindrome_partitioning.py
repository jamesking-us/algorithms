"""Palindrome partitioning: cut a string into the fewest pieces that each read the same both ways."""

from algoviz import Tracer


def palindrome_partitioning(s: str, t: Tracer) -> list[str]:
    """Return the pieces of a split of s into palindromes that uses the fewest cuts."""
    n = len(s)
    text = t.text("text", s)
    palindrome = t.table("palindrome", list(s), list(s))  # palindrome[i][j]: 1 if s[i..j] is a palindrome
    cuts = t.table("cuts", ["fewest"], list(s))  # cuts[j]: the fewest cuts that split s[0..j] into palindromes
    start = [0] * n  # where the last piece of that best split begins

    # A substring is a palindrome when its ends match and what lies between them is one.
    for length in range(1, n + 1):
        for i in range(n - length + 1):
            j = i + length - 1
            if not text.equal(i, text, j):
                palindrome.set(i, j, 0)
            elif length <= 2:
                palindrome.set(i, j, 1)  # nothing lies between the ends
            else:
                inside = palindrome.get(i + 1, j - 1)
                palindrome.set(i, j, inside)

    # The last piece of a split of s[0..j] is some palindrome s[i..j]; before it comes a shorter prefix.
    for j in range(n):
        text.range("piece", 0, j)
        whole = palindrome.get(0, j)
        if whole == 1:
            cuts.set(0, j, 0)  # the whole prefix is a palindrome: no cut needed
            continue
        best = -1
        for i in range(1, j + 1):
            text.range("piece", i, j)
            if palindrome.get(i, j) == 1:
                before = cuts.get(0, i - 1)
                if best == -1 or before + 1 < best:
                    best = before + 1
                    start[j] = i
        cuts.set(0, j, best)
    text.range("piece", 1, 0)
    if n == 0:
        return []
    t.set("fewest cuts", cuts.value(0, n - 1))

    # Walk back: each step takes off the last piece of the best split.
    pieces = []
    j = n - 1
    while j >= 0:
        i = start[j]
        cuts.mark(0, j, "path")
        palindrome.mark(i, j, "path")
        pieces.append(s[i : j + 1])
        j = i - 1
    pieces.reverse()
    t.set("pieces", " | ".join(pieces))
    return pieces


def run(input: dict, t: Tracer) -> None:
    palindrome_partitioning(input["text"], t)
