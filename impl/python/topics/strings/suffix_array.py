"""Suffix array: the suffixes of a text in sorted order, built by prefix doubling, with Kasai's LCP array and a search."""

from algoviz import TracedGrid, TracedText, Tracer

RANK, NEXT = 0, 1  # the rows of the table of keys: one column for each position of the text
SA, LCP = 0, 1  # the rows of the table of sorted suffixes: one column for each place in the order


def suffix_array(text: TracedText, t: Tracer) -> tuple[TracedGrid, TracedGrid]:
    """Sort the suffixes of a non-empty text by prefix doubling.

    Returns two tables. Row `sa` of the second lists the starting positions of the suffixes
    in sorted order; row `rank` of the first ends as its inverse, the place of every suffix
    in that order.
    """
    n = text.size()
    s = text.to_string()
    keys = t.table("keys", ["rank", "next"], list(s))
    order = t.table("sorted", ["sa", "lcp"], [str(j) for j in range(n)])

    # To begin with, a suffix is ranked by its first character alone.
    t.note("Rank every suffix by its first character")
    letters = sorted(set(s))
    for i in range(n):
        keys.set(RANK, i, letters.index(s[i]))

    def pair(i: int) -> tuple[int, int]:
        return keys.value(RANK, i), keys.value(NEXT, i)

    settled = [False] * n  # by place in the order: is the suffix there in its final place?
    k = 1  # the ranks say how the suffixes compare on their first k characters
    while True:
        # The first 2k characters of a suffix are its first k, then the first k of the suffix
        # k places on. A suffix that ends before that gets -1, which sorts before every rank.
        t.note(f"Sort by the first {2 * k} characters: pair each rank with the rank {k} to its right")
        for i in range(n):
            keys.set(NEXT, i, keys.value(RANK, i + k) if i + k < n else -1)
        by_pair = sorted(range(n), key=lambda i: (pair(i), i))
        for j in range(n):
            order.set(SA, j, by_pair[j])

        # Number the pairs in sorted order. Equal pairs are equal first 2k characters: one rank.
        ranks = [0] * n  # by place in the order
        for j in range(1, n):
            ranks[j] = ranks[j - 1] if pair(by_pair[j]) == pair(by_pair[j - 1]) else ranks[j - 1] + 1
        for j in range(n):
            keys.set(RANK, by_pair[j], ranks[j])
            alone = (j == 0 or ranks[j - 1] != ranks[j]) and (j == n - 1 or ranks[j + 1] != ranks[j])
            if alone and not settled[j]:
                order.mark(SA, j, "done")  # no other suffix shares its rank: it will not move again
                settled[j] = True
        if ranks[n - 1] == n - 1:  # every suffix has a rank of its own: the order is final
            break
        k *= 2
    return keys, order


def lcp_array(text: TracedText, keys: TracedGrid, order: TracedGrid) -> None:
    """Kasai's algorithm: fill row `lcp`.

    Entry j is the number of leading characters that the suffix in place j shares with the
    suffix in place j - 1, its neighbour in sorted order.
    """
    n = text.size()
    order.set(LCP, 0, 0)  # the first suffix has none before it
    shared = 0
    for i in range(n):  # the suffixes in the order of the text: each is the one before with a character removed
        j = keys.get(RANK, i)
        if j == 0:
            shared = 0
            continue
        neighbour = order.get(SA, j - 1)
        text.range("suffix", i, n - 1)
        text.range("neighbour", neighbour, n - 1)
        while i + shared < n and neighbour + shared < n and text.equal(i + shared, text, neighbour + shared):
            shared += 1
        order.set(LCP, j, shared)
        if shared > 0:
            shared -= 1  # the next suffix keeps all but the first of these characters
    text.range("suffix", 0, -1)
    text.range("neighbour", 0, -1)


def longest_repeat(text: TracedText, order: TracedGrid, t: Tracer) -> str:
    """The longest substring that occurs at least twice: the largest entry of row `lcp`."""
    best = 0
    for j in range(1, text.size()):
        if order.value(LCP, j) > order.value(LCP, best):
            best = j
    length = order.value(LCP, best)
    if length == 0:
        t.note("Every entry of lcp is 0: no character occurs twice")
        return ""
    start = order.value(SA, best)
    order.mark(LCP, best, "path")
    text.range("repeat", start, start + length - 1)
    repeat = text.to_string()[start : start + length]
    t.note(f'The largest entry of lcp is {length}: "{repeat}" is the longest substring that occurs twice')
    return repeat


def compare(text: TracedText, start: int, pattern: TracedText) -> int:
    """Compare the suffix that starts at `start` with the pattern.

    Returns -1 if the suffix sorts before the pattern, 0 if it begins with the pattern,
    and 1 if it sorts after it.
    """
    pattern.align(text, start)
    for c in range(pattern.size()):
        if start + c == text.size():
            return -1  # the suffix ran out first: a string sorts before any longer string it begins
        if not text.equal(start + c, pattern, c):
            return -1 if text.peek(start + c) < pattern.peek(c) else 1
    return 0


def find_all(text: TracedText, pattern: TracedText, order: TracedGrid, t: Tracer) -> list[int]:
    """Every position at which the non-empty pattern occurs in the text, in increasing order."""
    n = text.size()
    m = pattern.size()
    # Binary search for the first suffix that does not sort before the pattern: its place is in lo..hi.
    lo, hi = 0, n
    begins = False  # does the suffix in place hi begin with the pattern?
    t.set("lo", lo)
    t.set("hi", hi)
    while lo < hi:
        mid = (lo + hi) // 2
        start = order.get(SA, mid)
        verdict = compare(text, start, pattern)
        if verdict < 0:
            lo = mid + 1
            t.set("lo", lo)
        else:
            hi = mid
            begins = verdict == 0
            t.set("hi", hi)

    # The suffixes that begin with the pattern stand together in the order, and lcp says where they stop.
    found: list[int] = []
    if begins:
        j = lo
        found.append(order.value(SA, j))
        order.mark(SA, j, "path")
        j += 1
        while j < n and order.get(LCP, j) >= m:
            found.append(order.value(SA, j))
            order.mark(SA, j, "path")
            j += 1
    found.sort()
    return found


def run(input: dict, t: Tracer) -> None:
    text = t.text("text", input["text"])
    pattern = t.text("pattern", input["pattern"]) if "pattern" in input else None
    keys, order = suffix_array(text, t)
    lcp_array(text, keys, order)
    if pattern is not None:
        found = find_all(text, pattern, order, t)
        if found:
            t.set("matches", ", ".join(str(position) for position in found))
        else:
            t.note("The pattern does not occur in the text")
    else:
        longest_repeat(text, order, t)
