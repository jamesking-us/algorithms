"""Typosquat check: before installing a package, compare its name with the names in a registry of known
packages. A name that is in the registry passes. A name that is not, but is only an edit or two away from
one that is, is probably a typo, or a trap registered by someone who counts on that typo. A name that is
near nothing may have been made up. The edit distance is the classic dynamic programme; two cheap lower
bounds on it, from the lengths and from the letter counts, skip most of the registry without it."""

from algoviz import TracedGrid, Tracer

LENGTH_GAP, LETTER_GAP, DISTANCE = 0, 1, 2  # the columns of the registry table


def length_gap(a: str, b: str) -> int:
    """The difference in length. Every insertion or deletion changes the length by one, so the edit
    distance is at least this."""
    return abs(len(a) - len(b))


def letter_gap(a: str, b: str) -> int:
    """Count the letters that `a` has too many of and the letters it has too few of, compared with `b`.
    One edit can fix at most one of each, so the edit distance is at least the larger count."""
    counts = [0] * 128  # one counter per ASCII character
    for ch in a:
        counts[ord(ch)] += 1
    for ch in b:
        counts[ord(ch)] -= 1
    too_many = 0
    too_few = 0
    for count in counts:
        if count > 0:
            too_many += count
        else:
            too_few -= count
    return max(too_many, too_few)


def edit_distance(a: str, b: str, table: TracedGrid) -> int:
    """The fewest single-letter insertions, deletions and substitutions that turn `a` into `b`.
    Cell (i, j) holds the distance between the first i letters of `a` and the first j of `b`."""
    for i in range(len(a) + 1):
        table.set(i, 0, i)
    for j in range(1, len(b) + 1):
        table.set(0, j, j)
    for i in range(1, len(a) + 1):
        for j in range(1, len(b) + 1):
            change = 0 if a[i - 1] == b[j - 1] else 1
            best = table.value(i - 1, j - 1) + change  # keep or substitute a letter
            best = min(best, table.value(i - 1, j) + 1)  # delete a letter of a
            best = min(best, table.value(i, j - 1) + 1)  # insert a letter of b
            table.set(i, j, best)
    return table.value(len(a), len(b))


def check(proposed: str, registry: list[str], limit: int, board: TracedGrid, t: Tracer) -> tuple[str, int, int]:
    """Decide whether to trust a package name. Return the verdict, "known", "near" or "unknown", the
    registry entry it is or is nearest to (-1 if none is within `limit` edits), and the distance."""
    nearest = -1
    best = limit + 1
    computed = 0  # how many edit distances had to be worked out in full
    for k in range(len(registry)):
        name = registry[k]
        if name == proposed:
            board.set(k, DISTANCE, 0)
            board.mark(k, DISTANCE, "done")
            return "known", k, 0
        gap = length_gap(proposed, name)
        board.set(k, LENGTH_GAP, gap)
        if gap > limit:
            board.mark(k, LENGTH_GAP, "rejected")
            continue
        gap = letter_gap(proposed, name)
        board.set(k, LETTER_GAP, gap)
        if gap > limit:
            board.mark(k, LETTER_GAP, "rejected")
            continue
        table = t.table("distance to " + name, [""] + list(proposed), [""] + list(name))
        distance = edit_distance(proposed, name, table)
        computed += 1
        t.set("edit distances computed", computed)
        board.set(k, DISTANCE, distance)
        if distance <= limit:
            table.mark(len(proposed), len(name), "target")
            board.mark(k, DISTANCE, "target")
        else:
            table.mark(len(proposed), len(name), "visited")
            board.mark(k, DISTANCE, "visited")
        if distance < best:
            best = distance
            nearest = k
    if nearest >= 0:
        return "near", nearest, best
    return "unknown", -1, best


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "The same name")
    t.legend("rejected", "Too far already: skipped")
    t.legend("target", "Near: probably the name that was meant")
    t.legend("visited", "Not near")
    proposed = input["proposed"]
    registry = input["registry"]
    limit = input["max_distance"]
    t.set("proposed name", proposed)
    t.set("edit distances computed", 0)
    board = t.table("registry", registry, ["length gap", "letter gap", "distance"])
    verdict, nearest, distance = check(proposed, registry, limit, board, t)
    if verdict == "known":
        t.set("verdict", "known")
        t.note(f"{proposed} is in the registry: install it")
    elif verdict == "near":
        t.set("verdict", "likely typosquat")
        t.note(f"{proposed} is not in the registry, but {registry[nearest]} is, {distance} "
               f"edit{'s' if distance > 1 else ''} away. Do not install it: this is what a typo, or a package "
               "planted to catch one, looks like")
    else:
        t.set("verdict", "unknown name")
        t.note(f"{proposed} is not in the registry and is not within {limit} edits of any name in it: "
               "it may have been made up. Do not install it without checking where the name came from")
