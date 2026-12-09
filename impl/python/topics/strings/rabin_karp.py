"""Rabin-Karp: compare one number per position, a rolling hash, and characters only when the numbers agree."""

from algoviz import TracedText, Tracer

BASE = 256  # a string is read as a number with one base-256 digit per character
MODULUS = 101  # a small prime: the hashes stay readable, and now and then two strings share one


def hash_of(s: TracedText, length: int) -> int:
    """The first `length` characters, read as a number in base BASE, modulo MODULUS."""
    value = 0
    for k in range(length):
        value = (value * BASE + ord(s.get(k))) % MODULUS
    return value


def find_all(text: TracedText, pattern: TracedText, t: Tracer) -> list[int]:
    """Every position of the text at which the pattern occurs."""
    n = text.size()
    m = pattern.size()
    found: list[int] = []
    if m > n:
        return found
    high = 1  # the weight of a window's first character: BASE^(m-1) mod MODULUS
    for _ in range(m - 1):
        high = high * BASE % MODULUS
    target = hash_of(pattern, m)
    t.set("pattern hash", target)
    window = hash_of(text, m)
    spurious = 0
    for start in range(n - m + 1):
        text.range("window", start, start + m - 1)
        t.set("window hash", window)
        if window == target:
            # Equal hashes only say that the strings may be equal: compare them.
            pattern.align(text, start)
            matched = 0
            while matched < m and text.equal(start + matched, pattern, matched):
                matched += 1
            if matched == m:
                found.append(start)
                for i in range(start, start + m):
                    text.mark(i, "done")
                t.set("matches", ", ".join(str(position) for position in found))
            else:
                spurious += 1
                t.set("spurious hits", spurious)
        if start + m < n:
            # Roll the hash: take out the character that leaves the window, bring in the next one.
            leaving = ord(text.get(start))
            entering = ord(text.get(start + m))
            window = (window + MODULUS - leaving * high % MODULUS) % MODULUS
            window = (window * BASE + entering) % MODULUS
    return found


def run(input: dict, t: Tracer) -> None:
    text = t.text("text", input["text"])
    pattern = t.text("pattern", input["pattern"])
    found = find_all(text, pattern, t)
    if not found:
        t.note("The pattern does not occur in the text")
