"""Manacher: the longest palindromic substring in linear time, by reusing the palindromes already found."""

from algoviz import Tracer

SEPARATOR = "#"  # any character will do: separators are only ever compared with separators


def longest_palindrome(text: str, t: Tracer) -> str:
    """The longest substring of the text that reads the same in both directions; the first, if several.

    The work is done on the text with a separator before, between and after its characters:
    ABBA becomes #A#B#B#A#. There every palindrome has odd length and a single centre, on a
    letter or on a separator, and its radius is the length of the palindrome in the text.
    """
    s = t.text("text", SEPARATOR + "".join(ch + SEPARATOR for ch in text))
    n = s.size()
    radius = t.table("radius", ["radius"], list(s.to_string()))
    centre = 0  # of the palindromes found so far, the one that reaches furthest right
    right = 0  # is s[2 * centre - right .. right]
    best = 0  # the centre with the largest radius
    for i in range(n):
        s.pointer("i", i)
        r = 0
        if i < right:
            # Inside that palindrome, i is the mirror image of 2 * centre - i.
            mirrored = radius.get(0, 2 * centre - i)
            if mirrored < right - i:
                radius.set(0, i, mirrored)  # the mirrored palindrome fits inside: nothing to compare
                continue
            r = right - i  # it reaches the edge: at least this much, maybe more
        while i - r - 1 >= 0 and i + r + 1 < n and s.equal(i - r - 1, s, i + r + 1):
            r += 1
        radius.set(0, i, r)
        if i + r > right:
            centre = i
            right = i + r
            s.range("palindrome", centre - r, right)
            s.pointer("centre", centre)
        if r > radius.value(0, best):
            best = i
    length = radius.value(0, best)
    for k in range(best - length + 1, best + length, 2):  # the letters between the separators
        s.mark(k, "path")
    start = (best - length) // 2  # back from positions with separators to positions in the text
    answer = text[start : start + length]
    t.set("longest palindrome", answer)
    return answer


def run(input: dict, t: Tracer) -> None:
    longest_palindrome(input["text"], t)
