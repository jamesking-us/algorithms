"""Three-way merge: two people (or two agents) each changed their own copy of a file, and the version
both started from, the base, is still known. Line each copy up with the base, then walk the three
together. Where all three agree the line is kept. Between such lines lies a region that someone changed:
if only one side changed it, take that side; if both made the same change, take it once; if they differ,
it is a conflict that the merge cannot decide. Every letter here stands for one line of the file."""

from algoviz import TracedText, Tracer


def align(base: str, side: str) -> list[int]:
    """Line `side` up with `base` along a longest common subsequence. Return, for each line of the
    base, the line of `side` it is matched with, or -1 if the side changed or deleted it."""
    n = len(base)
    m = len(side)
    longest = [[0] * (m + 1) for _ in range(n + 1)]  # longest[i][j]: the most lines base[i:] and side[j:] share
    for i in range(n - 1, -1, -1):
        for j in range(m - 1, -1, -1):
            if base[i] == side[j]:
                longest[i][j] = longest[i + 1][j + 1] + 1
            else:
                longest[i][j] = max(longest[i + 1][j], longest[i][j + 1])
    match = [-1] * n
    i = 0
    j = 0
    while i < n and j < m:
        if base[i] == side[j]:
            match[i] = j
            i += 1
            j += 1
        elif longest[i + 1][j] >= longest[i][j + 1]:
            i += 1
        else:
            j += 1
    return match


def show(lines: str) -> str:
    """A region as it is named in a caption."""
    return lines if lines else "nothing"


def merge(base: TracedText, ours: TracedText, theirs: TracedText, merged: TracedText, t: Tracer) -> int:
    """Merge the changes of both sides into `merged`. Return the number of conflicts."""
    base_lines = base.to_string()
    our_lines = ours.to_string()
    their_lines = theirs.to_string()
    in_ours = align(base_lines, our_lines)
    in_theirs = align(base_lines, their_lines)
    n = len(base_lines)
    for i in range(n):  # a base line that both sides kept is stable: the walk synchronises on these
        if in_ours[i] >= 0 and in_theirs[i] >= 0:
            base.mark(i, "visited")
            ours.mark(in_ours[i], "visited")
            theirs.mark(in_theirs[i], "visited")
    conflicts = 0
    b = 0  # how far the walk has come in the base, in ours and in theirs
    o = 0
    th = 0
    while b < n or o < len(our_lines) or th < len(their_lines):
        # The region runs up to the next stable line; if that line is next in all three, the region
        # is instead the run of stable lines that starts there.
        end = b
        while end < n and (in_ours[end] < 0 or in_theirs[end] < 0):
            end += 1
        our_end = in_ours[end] if end < n else len(our_lines)
        their_end = in_theirs[end] if end < n else len(their_lines)
        stable = end == b and our_end == o and their_end == th
        if stable:
            while end < n and in_ours[end] == our_end and in_theirs[end] == their_end:
                end += 1
                our_end += 1
                their_end += 1
        base.range("region", b, end - 1)
        ours.range("region", o, our_end - 1)
        theirs.range("region", th, their_end - 1)
        was = base_lines[b:end]
        mine = our_lines[o:our_end]
        yours = their_lines[th:their_end]
        taken = was  # what goes into the merged file for this region
        state = ""
        if stable:
            pass
        elif mine == yours:
            taken = mine
            state = "done"
            t.note(f"Both sides turned {show(was)} into {show(mine)}: the same change, taken once")
        elif mine == was:
            taken = yours
            state = "path"
            t.note(f"Only theirs changed this region, {show(was)} into {show(yours)}: take theirs")
        elif yours == was:
            taken = mine
            state = "frontier"
            t.note(f"Only ours changed this region, {show(was)} into {show(mine)}: take ours")
        else:
            conflicts += 1
            taken = "<" + mine + "|" + yours + ">"
            state = "target"
            t.set("conflicts", conflicts)
            t.note(f"Conflict: the base had {show(was)}, ours has {show(mine)} and theirs has {show(yours)}. "
                   "Both are written out between markers for someone to choose")
        at = merged.size()
        if taken != "":
            merged.append(taken)
        if state != "":
            for k in range(at, merged.size()):
                merged.mark(k, state)
        b = end
        o = our_end
        th = their_end
    base.range("region", 0, -1)
    ours.range("region", 0, -1)
    theirs.range("region", 0, -1)
    return conflicts


def run(input: dict, t: Tracer) -> None:
    t.legend("visited", "Stable: the same line in all three")
    t.legend("frontier", "Taken from ours")
    t.legend("path", "Taken from theirs")
    t.legend("done", "Same change on both sides")
    t.legend("target", "Conflict")
    ours = t.text("ours", input["ours"])
    base = t.text("base", input["base"])
    theirs = t.text("theirs", input["theirs"])
    merged = t.text("merged", "")
    t.set("conflicts", 0)
    conflicts = merge(base, ours, theirs, merged, t)
    if conflicts == 0:
        t.note(f"A clean merge: {merged.to_string()} holds every change from both sides")
    else:
        t.note(f"The merge stops with {conflicts} conflict{'s' if conflicts > 1 else ''} left to resolve by hand")
