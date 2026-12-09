"""Edit distance (Levenshtein): the fewest single-character edits that turn one string into another."""

from algoviz import Tracer

GAP = "-"


def edit_distance(a: str, b: str, t: Tracer) -> tuple[str, str]:
    """Line a up with b using the fewest edits. Return both strings, padded with "-" at the gaps.

    A column holding two equal characters is a match and costs nothing. Two different
    characters are a replacement, a gap under a character is a deletion, and a gap above a
    character is an insertion.
    """
    dp = t.table("dp", [""] + list(a), [""] + list(b))
    for i in range(len(a) + 1):
        dp.set(i, 0, i)  # delete all i characters
    for j in range(1, len(b) + 1):
        dp.set(0, j, j)  # insert all j characters

    for i in range(1, len(a) + 1):
        for j in range(1, len(b) + 1):
            if a[i - 1] == b[j - 1]:
                diagonal = dp.get(i - 1, j - 1)
                dp.set(i, j, diagonal)  # the characters match: no edit
            else:
                diagonal = dp.get(i - 1, j - 1)  # replace
                above = dp.get(i - 1, j)  # delete
                left = dp.get(i, j - 1)  # insert
                dp.set(i, j, 1 + min(diagonal, above, left))
    t.set("distance", dp.value(len(a), len(b)))

    # Walk back from the corner. Each step that costs an edit is on the path.
    top = []
    bottom = []
    i, j = len(a), len(b)
    while i > 0 or j > 0:
        if i > 0 and j > 0 and a[i - 1] == b[j - 1]:
            dp.mark(i, j, "visited")  # match: keep the character
            top.append(a[i - 1])
            bottom.append(b[j - 1])
            i -= 1
            j -= 1
        elif i > 0 and j > 0 and dp.value(i, j) == dp.value(i - 1, j - 1) + 1:
            dp.mark(i, j, "path")  # replace a[i - 1] with b[j - 1]
            top.append(a[i - 1])
            bottom.append(b[j - 1])
            i -= 1
            j -= 1
        elif i > 0 and dp.value(i, j) == dp.value(i - 1, j) + 1:
            dp.mark(i, j, "path")  # delete a[i - 1]
            top.append(a[i - 1])
            bottom.append(GAP)
            i -= 1
        else:
            dp.mark(i, j, "path")  # insert b[j - 1]
            top.append(GAP)
            bottom.append(b[j - 1])
            j -= 1
    top.reverse()
    bottom.reverse()
    return "".join(top), "".join(bottom)


def run(input: dict, t: Tracer) -> None:
    edit_distance(input["a"], input["b"], t)
