"""Edit formats, search and replace: an agent changes a file by naming a piece of text that is in
it and the text to put in its place. The edit is applied only if the search text occurs exactly
once: no match means the file is not what the agent thinks it is, and two matches leave it unclear
which one was meant.

No language model runs here: the edits are scripted, where a real agent's model would write them."""

from algoviz import TracedText, Tracer


def find_matches(file: TracedText, search: TracedText) -> list[int]:
    """Where the search text occurs in the file. Stops at the second match: two is already too many."""
    n = file.size()
    m = search.size()
    matches: list[int] = []
    for start in range(n - m + 1):
        search.align(file, start)
        matched = 0
        while matched < m and file.equal(start + matched, search, matched):
            matched += 1
        if matched == m:
            matches.append(start)
            if len(matches) == 2:
                break
    return matches


def apply_edit(file: TracedText, search: TracedText, replacement: str) -> list[int]:
    """Replace the one occurrence of the search text. Return where it matched (at most two places
    are reported); the file changes only if that is exactly one place."""
    matches = find_matches(file, search)
    if len(matches) == 1:
        at = matches[0]
        search.align(file, at)
        file.splice(at, search.size(), replacement)
        for i in range(at, at + len(replacement)):
            file.mark(i, "done")
    return matches


def apply_all(file: TracedText, edits: list[dict], t: Tracer) -> list[int]:
    """Apply the edits one after another, each to the file the earlier ones left. Return the number
    of matches each edit found (2 stands for two or more)."""
    search = t.text("search", "")
    replace = t.text("replace", "")
    counts = []
    applied = 0
    for k, edit in enumerate(edits):
        if counts and counts[-1] == 2:
            file.range("first match", 0, -1)  # the refused edit's two matches are no longer shown
            file.range("second match", 0, -1)
        search.splice(0, search.size(), edit["search"])
        replace.splice(0, replace.size(), edit["replace"])
        matches = apply_edit(file, search, edit["replace"])
        if len(matches) == 1:
            applied += 1
            t.set(f"edit {k + 1}", f"applied at position {matches[0]}")
        elif len(matches) == 0:
            t.set(f"edit {k + 1}", "refused, no match")
            t.note(f"Edit {k + 1}: the search text is nowhere in the file. The file is not what the edit "
                   "was written against, so the edit is refused and nothing changes")
        else:
            file.range("first match", matches[0], matches[0] + search.size() - 1)
            file.range("second match", matches[1], matches[1] + search.size() - 1)
            t.set(f"edit {k + 1}", "refused, more than one match")
            t.note(f"Edit {k + 1}: the search text matches at position {matches[0]} and again at "
                   f"{matches[1]}, and nothing says which was meant. The edit is refused and nothing changes")
        counts.append(len(matches))
        t.set("edits applied", f"{applied} of {k + 1}")
    return counts


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Replaced")
    file = t.text("file", input["file"])
    apply_all(file, input["edits"], t)
