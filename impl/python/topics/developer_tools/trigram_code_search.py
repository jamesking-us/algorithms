"""Trigram index for code search: to find a string in many files without reading them all, index every
file by the three-character pieces (trigrams) it contains. Each trigram has a posting list: the files it
occurs in. A file that contains the query must contain every trigram of the query, so intersecting those
posting lists gives the only files that can match. They are candidates, not answers: each is then read
to confirm, because the trigrams may all be there without being next to each other."""

from algoviz import TracedGrid, Tracer


def trigrams(text: str) -> list[str]:
    """The distinct three-character pieces of a text, in order of first appearance."""
    found: list[str] = []
    for i in range(len(text) - 2):
        piece = text[i:i + 3]
        if piece not in found:
            found.append(piece)
    return found


def build_index(contents: list[str]) -> dict[str, list[int]]:
    """The posting list of every trigram: the numbers of the files that contain it, ascending."""
    index: dict[str, list[int]] = {}
    for file, content in enumerate(contents):
        for piece in trigrams(content):
            index.setdefault(piece, []).append(file)
    return index


def intersect(a: list[int], b: list[int]) -> list[int]:
    """The numbers in both of two ascending lists, found by walking the two together."""
    both: list[int] = []
    i = 0
    j = 0
    while i < len(a) and j < len(b):
        if a[i] == b[j]:
            both.append(a[i])
            i += 1
            j += 1
        elif a[i] < b[j]:
            i += 1
        else:
            j += 1
    return both


def search(query: str, contents: list[str], index: dict[str, list[int]], lists: TracedGrid, files: TracedGrid,
           t: Tracer) -> tuple[list[int], list[int]]:
    """Find the files that contain the query. Return the candidates the index gives and, of those,
    the files that really match."""
    candidates = list(range(len(contents)))  # without a trigram to look up, every file is a candidate
    t.set("candidates", len(candidates))
    for piece in trigrams(query):
        row = lists.add_row('"' + piece + '"')
        posting = index.get(piece, [])
        for file in posting:
            lists.set_text(row, file, "x")
        candidates = intersect(candidates, posting)
        for file in candidates:
            lists.mark(row, file, "frontier")
        t.set("candidates", len(candidates))
        if not candidates:
            break  # no file has every trigram so far: nothing can match
    matches: list[int] = []
    scanned = 0
    t.set("files read", scanned)
    for file in candidates:  # confirm each candidate by reading it
        files.mark(file, 0, "active")
        scanned += 1
        t.set("files read", scanned)
        if query in contents[file]:
            matches.append(file)
            files.set_text(file, 0, "yes")
            files.mark(file, 0, "done")
        else:
            files.set_text(file, 0, "no")
            files.mark(file, 0, "path")
    return candidates, matches


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Still a candidate")
    t.legend("active", "Being read")
    t.legend("done", "Contains the query")
    t.legend("path", "Read for nothing")
    names = input["names"]
    contents = input["contents"]
    query = input["query"]
    index = build_index(contents)
    t.set("query", '"' + query + '"')
    t.set("trigrams in the index", len(index))
    files = t.table("files", [names[f] + ": " + contents[f] for f in range(len(names))], ["match"])
    lists = t.table("posting lists", [], names)
    if len(query) < 3:
        t.note("The query is shorter than three characters and so has no trigram: the index cannot rule out "
               "any file, and every file must be read")
    candidates, matches = search(query, contents, index, lists, files, t)
    if len(query) >= 3 and len(matches) < len(candidates):
        t.note(f"{len(candidates) - len(matches)} of the {len(candidates)} candidates had every trigram of the "
               "query but not the query: the trigrams were there, just not side by side")
    t.note(f"{len(matches)} of {len(names)} files match, found by reading {len(candidates)} of them")
