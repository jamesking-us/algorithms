"""Z algorithm: for every position of a string, how far the text from there on agrees with the string's start."""

from algoviz import TracedGrid, TracedText, Tracer

SEPARATOR = "$"  # must occur in neither the pattern nor the text


def z_array(s: TracedText, t: Tracer) -> TracedGrid:
    """z[i] is the length of the longest stretch starting at i that is also a prefix of s.

    z[0] is left empty: the whole string agrees with itself and that says nothing.
    """
    n = s.size()
    z = t.table("z", ["z"], list(s.to_string()))
    left = 0  # the Z-box s[left..right] is a copy of the prefix s[0..right-left],
    right = 0  # and of all such copies found so far it is the one that reaches furthest right
    for i in range(1, n):
        s.pointer("i", i)
        length = 0
        if i <= right:
            # Inside the box, position i looks like position i - left of the prefix.
            mirrored = z.get(0, i - left)
            if mirrored < right - i + 1:
                z.set(0, i, mirrored)  # that stretch ends inside the box: nothing to compare
                continue
            length = right - i + 1  # it reaches the end of the box: carry on from there
        while i + length < n and s.equal(length, s, i + length):
            length += 1
        z.set(0, i, length)
        if length > 0 and i + length - 1 > right:
            left = i
            right = i + length - 1
            s.range("box", left, right)
            s.range("prefix", 0, right - left)
    return z


def find_all(text: str, pattern: str, t: Tracer) -> list[int]:
    """Every position of the text at which the pattern occurs."""
    m = len(pattern)
    s = t.text("string", pattern + SEPARATOR + text)
    z = z_array(s, t)
    found: list[int] = []
    for i in range(m + 1, s.size()):
        if z.value(0, i) == m:  # the whole pattern is repeated here
            found.append(i - m - 1)
            for k in range(i, i + m):
                s.mark(k, "done")
            t.set("matches", ", ".join(str(position) for position in found))
    return found


def run(input: dict, t: Tracer) -> None:
    if "pattern" in input:
        found = find_all(input["text"], input["pattern"], t)
        if not found:
            t.note("The pattern does not occur in the text")
    else:
        z_array(t.text("string", input["text"]), t)
