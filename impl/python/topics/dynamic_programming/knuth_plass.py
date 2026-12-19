"""Knuth-Plass line breaking: split a paragraph into lines of a given width so that the lines are as even as
possible, instead of filling each line as full as it will go.

A line of words i..j-1 is as long as their letters plus one space between each pair. Its badness is the
square of the room left over, except on the last line, which may end short for free. First fit puts each
word on the current line if it fits and starts a new line if not. Least badness tries every place to
break: best[j], the least total badness of a paragraph that ends a line after word j, is the smallest
best[i] + badness(i, j) over every line i..j-1 that fits.
"""

from algoviz import TracedArray, TracedGrid, TracedPlane, Tracer

LINE_STATES = ("frontier", "tree")  # alternate lines of a layout in these colours


def line_width(lengths: list[int], i: int, j: int) -> int:
    """The width of a line holding words i..j-1, with one space between neighbours."""
    width = j - i - 1
    for k in range(i, j):
        width += lengths[k]
    return width


def badness(width: int, room: int, last: bool) -> int:
    """The square of the space left on a line; the last line may end short for free."""
    return 0 if last else (room - width) * (room - width)


def first_fit(words: TracedArray, room: int) -> list[int]:
    """Fill each line as far as it will go. Returns the index after the last word of every line."""
    breaks = []
    start = 0
    width = 0
    for k in range(words.size()):
        length = words.get(k)
        if k > start and width + 1 + length > room:
            breaks.append(k)  # word k does not fit: the line ends before it
            start = k
            width = length
        else:
            width = length if k == start else width + 1 + length
        words.range("line", start, k)
    breaks.append(words.size())
    words.range("line", 1, 0)
    return breaks


def least_badness(words: TracedArray, best: TracedGrid, names: list[str], lengths: list[int], room: int) -> list[int]:
    """Fill best[j] for every j by trying each line that can end after word j. Returns the chosen line ends."""
    n = len(lengths)
    starts = [0] * (n + 1)  # starts[j]: where the last line of the best paragraph up to j begins
    best.set(0, 0, 0)
    for j in range(1, n + 1):
        words.pointer("line ends", j - 1)
        choice, lowest = -1, 0
        for i in range(j - 1, -1, -1):  # longer and longer last lines, until one no longer fits
            width = line_width(lengths, i, j)
            if width > room:
                break
            words.range("line", i, j - 1)
            cost = best.get(0, i) + badness(width, room, j == n)
            if choice < 0 or cost < lowest:
                choice, lowest = i, cost
        best.set(0, j, lowest)
        starts[j] = choice
        best.set_text(1, j, names[choice])
    words.range("line", 1, 0)
    words.pointer("line ends", -1)
    breaks = []
    j = n
    while j > 0:  # follow the choices back from the end
        best.mark(0, j, "path")
        breaks.append(j)
        j = starts[j]
    best.mark(0, 0, "path")
    breaks.reverse()
    return breaks


def total_badness(lengths: list[int], breaks: list[int], room: int) -> int:
    total = 0
    start = 0
    for end in breaks:
        total += badness(line_width(lengths, start, end), room, end == len(lengths))
        start = end
    return total


def draw(page: TracedPlane, names: list[str], lengths: list[int], breaks: list[int], room: int) -> None:
    """Set the paragraph on the page: a box for each word, and the room left over on each line shaded."""
    start = 0
    for line, end in enumerate(breaks):
        y = -line
        x = 0
        for k in range(start, end):
            page.path(f"word {k + 1}", [(x, y - 0.3), (x + lengths[k], y - 0.3), (x + lengths[k], y + 0.3),
                                 (x, y + 0.3)], state=LINE_STATES[line % 2], fill=True)
            page.add(x + lengths[k] / 2.0, y, names[k])
            x += lengths[k] + 1
        x -= 1
        if end < len(lengths) and x < room:
            page.path(f"room {line + 1}", [(x, y - 0.3), (room, y - 0.3), (room, y + 0.3), (x, y + 0.3)],
                      state="rejected", fill=True)
        start = end


def page(t: Tracer, id: str, room: int, lines: int) -> TracedPlane:
    plane = t.plane(id, {"x_min": -1, "x_max": room + 1, "y_min": -lines, "y_max": 1})
    plane.path("margin", [(room, 0.6), (room, 0.4 - lines)], state="target")
    return plane


def run(input: dict, t: Tracer) -> None:
    t.legend("rejected", "Room left over")
    t.legend("target", "Right margin")
    names = input["text"].split(" ")
    room = input["width"]
    lengths = [len(name) for name in names]
    words = t.labelled_array("words", lengths, names)
    t.set("width", room)

    t.note("First fit: put each word on the current line if it fits there")
    greedy = first_fit(words, room)
    t.set("first fit badness", total_badness(lengths, greedy, room))
    draw(page(t, "first fit", room, len(greedy)), names, lengths, greedy, room)

    t.note("Least badness: best[j] is the least total badness of the paragraph up to a line ending after word j")
    best = t.table("best", ["badness", "line starts"], ["start"] + names)
    chosen = least_badness(words, best, names, lengths, room)
    t.set("least badness", total_badness(lengths, chosen, room))
    draw(page(t, "least badness", room, len(chosen)), names, lengths, chosen, room)
