"""Line blame: for every line of a file as it is now, find the commit that introduced it. Walk the
history backwards. At each commit, line the file up with its parent's version: a line that the parent
already has is passed on to the parent, at whatever position it has there, and a line with no partner
was introduced by this commit and is settled. A commit can be ignored, as one that only reformats: the
lines it changed are then passed on by position, so the blame falls on whoever wrote them before."""

from algoviz import TracedGrid, Tracer


def align(old: list[str], new: list[str]) -> list[int]:
    """Line `new` up with `old` along a longest common subsequence. Return, for each line of `new`,
    the line of `old` it is matched with, or -1 if it is not in `old`."""
    n = len(old)
    m = len(new)
    longest = [[0] * (m + 1) for _ in range(n + 1)]  # longest[i][j]: the most lines old[i:] and new[j:] share
    for i in range(n - 1, -1, -1):
        for j in range(m - 1, -1, -1):
            if old[i] == new[j]:
                longest[i][j] = longest[i + 1][j + 1] + 1
            else:
                longest[i][j] = max(longest[i + 1][j], longest[i][j + 1])
    match = [-1] * m
    i = 0
    j = 0
    while i < n and j < m:
        if old[i] == new[j]:
            match[j] = i
            i += 1
            j += 1
        elif longest[i + 1][j] >= longest[i][j + 1]:
            i += 1
        else:
            j += 1
    return match


def by_position(match: list[int], old_count: int) -> list[int]:
    """For an ignored commit: where a run of lines replaced a run of the same length, pair them off
    in order, so that each changed line leads to the line it was before. Other runs stay unmatched."""
    paired = list(match)
    before = -1  # the last old line matched so far
    j = 0
    while j < len(match):
        if match[j] >= 0:
            before = match[j]
            j += 1
            continue
        end = j
        while end < len(match) and match[end] < 0:
            end += 1
        after = match[end] if end < len(match) else old_count
        if after - before - 1 == end - j:
            for k in range(j, end):
                paired[k] = before + 1 + (k - j)
        j = end
    return paired


def blame(versions: list[list[str]], names: list[str], ignored: list[bool], table: TracedGrid, t: Tracer) -> list[int]:
    """Return, for each line of the last version, the number of the commit that introduced it."""
    last = len(versions) - 1
    lines = len(versions[last])
    at = list(range(lines))  # where each line is in the version being looked at, or -1 once it is settled
    owner = [-1] * lines
    unsettled = lines
    for c in range(last, -1, -1):
        if unsettled == 0:
            break
        t.set("commit", names[c])
        match: list[int] = []  # for each line of this version, its line in the parent's version, or -1
        through = match  # the same, after pairing off what an ignored commit changed
        if c > 0:
            match = align(versions[c - 1], versions[c])
            through = by_position(match, len(versions[c - 1])) if ignored[c] else match
            same = sum(1 for line in match if line >= 0)
            t.note(f"The diff of {names[c]} against {names[c - 1]}: {same} lines kept, {len(match) - same} added, "
                   f"{len(versions[c - 1]) - same} removed" + (". This commit is ignored" if ignored[c] else ""))
        for row in range(lines):
            if at[row] < 0:
                continue
            table.set(row, c, at[row] + 1)
            if c > 0 and through[at[row]] >= 0:
                table.mark(row, c, "frontier" if match[at[row]] >= 0 else "visited")
                at[row] = through[at[row]]  # the parent has this line: the question passes to the parent
            else:
                table.mark(row, c, "done")  # no earlier version has it: this commit introduced the line
                owner[row] = c
                at[row] = -1
                unsettled -= 1
        t.set("lines not settled", unsettled)
    return owner


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "The parent has this line too: look there")
    t.legend("done", "Introduced here: this commit is blamed")
    t.legend("visited", "Changed by an ignored commit: passed on by position")
    names = [commit["name"] for commit in input["commits"]]
    versions = [list(commit["lines"]) for commit in input["commits"]]
    ignored = [name in input["ignore"] for name in names]
    table = t.table("history of each line", versions[-1], names)
    owner = blame(versions, names, ignored, table, t)
    counts = [0] * len(names)
    for c in owner:
        counts[c] += 1
    tally = ", ".join(f"{names[c]} {counts[c]}" for c in range(len(names)) if counts[c] > 0)
    if any(ignored):
        skipped = ", ".join(names[c] for c in range(len(names)) if ignored[c])
        t.note(f"With {skipped} ignored, the lines it only changed lead back to the commits that wrote them. "
               f"Lines blamed: {tally}")
    else:
        t.note(f"Lines blamed: {tally}. Each line is blamed on the last commit that changed it, whatever the "
               "change was")
