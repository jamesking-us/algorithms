"""Kasai's algorithm: the LCP array of a text from its suffix array in O(n), carrying the shared length from one suffix to the next."""

from algoviz import TracedGrid, TracedText, Tracer

SA, LCP = 0, 1  # the rows of the table of sorted suffixes: one column for each place in the order


def sorted_suffixes(s: str) -> list[int]:
    """The suffix array, by plain comparison of the suffixes: the input to Kasai's algorithm, not part of it."""
    return sorted(range(len(s)), key=lambda i: s[i:])


def lcp_array(text: TracedText, order: TracedGrid, rank: TracedGrid, t: Tracer) -> list[int]:
    """Fill row `lcp` of `order`: entry k is how many leading characters the suffix in place k
    shares with the suffix in place k - 1, its neighbour in sorted order. Entry 0 is 0.

    The suffixes are taken in the order of the text, so that each is the one before with its first
    character removed, and the shared length h carries over less one.
    """
    n = text.size()
    s = text.to_string()
    suffix = t.text("suffix", s)  # the suffix at i, whose first character is cut off as i moves on
    neighbour = t.text("neighbour", "")  # the suffix just before it in sorted order
    neighbour.align(suffix, 0)
    order.set(LCP, 0, 0)  # the first suffix has nothing before it
    h = 0
    t.set("h", h)
    shown = 0  # how many characters the range "first h" covers
    for i in range(n):
        if i > 0:
            suffix.remove(0)  # the h - 1 characters still marked are still shared, with the new neighbour too
        text.pointer("i", i)
        k = rank.get(0, i)
        j = -1
        if k == 0:
            h = 0  # the smallest suffix has no neighbour (h is already 0: a larger h would put a suffix before it)
            text.pointer("j", j)
            neighbour.clear()
        else:
            j = order.get(SA, k - 1)
            text.pointer("j", j)
            neighbour.splice(0, neighbour.size(), s[j:])
        if h > 0 or shown > 0:
            neighbour.range("first h", 0, h - 1)  # known to be shared before any comparison
            shown = h
        if k == 0:
            continue
        while i + h < n and j + h < n and suffix.equal(h, neighbour, h):
            suffix.mark(h, "done")
            h += 1
        order.set(LCP, k, h)
        if h > 0:
            h -= 1  # the next suffix keeps all but the first of these characters
        t.set("h", h)
    text.pointer("i", -1)
    text.pointer("j", -1)
    if shown > 0:
        neighbour.range("first h", 0, -1)
    return [order.value(LCP, k) for k in range(n)]


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Shared")
    s = input["text"]
    n = len(s)
    text = t.text("text", s)
    order = t.table("sorted", ["sa", "lcp"], [str(k) for k in range(n)])
    rank = t.table("rank", ["rank"], list(s))

    # The suffix array is given; its inverse, rank, says where each suffix stands in the order.
    t.note("The suffix array lists the suffixes in sorted order; rank is its inverse")
    sa = sorted_suffixes(s)
    for k in range(n):
        order.set(SA, k, sa[k])
    for k in range(n):
        i = order.get(SA, k)
        rank.set(0, i, k)

    lcp = lcp_array(text, order, rank, t)

    # Every substring is the beginning of a suffix; lcp[k] of those beginnings were already counted with the suffix before.
    total = n * (n + 1) // 2
    repeated = sum(lcp)
    t.set("distinct substrings", total - repeated)
    t.note(f"{total} substrings counted at every place they start, less the {repeated} that lcp says "
           f"the suffix before already began with: {total - repeated} distinct")
