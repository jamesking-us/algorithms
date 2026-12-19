"""Rebasing: move a branch so that it starts from another commit. Find the merge base, the nearest
commit both lines of history share, by walking back through parents. Then replay each commit of the
branch on top of the new base, oldest first: the change a commit made to its parent is applied to the new
tip as a three-way merge, and the result is a new commit with a new parent and so a new id. A commit
whose change is already there is dropped, and a conflict stops the replay. Merging the same two tips
instead makes one commit with two parents and rewrites nothing. Every letter stands for one line."""

from algoviz import TracedGraph, TracedText, Tracer


def fnv1a(text: str) -> int:
    """32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits."""
    h = 2166136261
    for ch in text:
        h ^= ord(ch)
        h = (h * 16777619) % 4294967296
    return h


def hex4(h: int) -> str:
    """A 32-bit hash folded to 16 bits by xoring its halves, as four hexadecimal digits."""
    folded = (h >> 16) ^ (h % 65536)
    digits = "0123456789abcdef"
    out = ""
    for shift in range(12, -4, -4):
        out += digits[(folded >> shift) % 16]
    return out


class History:
    """Commits, each with one parent (-1 for the first), the file as it is at that commit, and an id
    that is the hash of the parent's id, the file and the message. A merge commit has a second parent."""

    def __init__(self) -> None:
        self.names: list[str] = []
        self.parent: list[int] = []
        self.other: list[int] = []  # the second parent of a merge commit, or -1
        self.files: list[str] = []
        self.ids: list[str] = []
        self.picture: TracedGraph | None = None

    def add(self, name: str, parent: int, file: str, message: str, other: int = -1) -> int:
        above = self.ids[parent] if parent >= 0 else ""
        if other >= 0:
            above += "+" + self.ids[other]
        self.names.append(name)
        self.parent.append(parent)
        self.other.append(other)
        self.files.append(file)
        self.ids.append(hex4(fnv1a(above + "|" + file + "|" + message)))
        return len(self.names) - 1

    def mark(self, commit: int, state: str) -> None:
        if self.picture is not None:
            self.picture.mark_node(commit, state)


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
    """A run of lines as it is named in a caption."""
    return lines if lines else "nothing"


def replay(before: TracedText, after: TracedText, tip: TracedText, t: Tracer) -> int:
    """Apply to `tip` the change that turns `before` into `after`: a three-way merge whose base is
    `before`. Return how many regions of the tip were changed, or -1 at a conflict."""
    base = before.to_string()
    theirs = after.to_string()
    ours = tip.to_string()
    in_ours = align(base, ours)
    in_theirs = align(base, theirs)
    n = len(base)
    b = 0  # how far the walk has come in the base, in the tip and in the commit
    o = 0
    th = 0
    shift = 0  # how much longer the tip has grown through the regions already applied
    applied = 0
    while b < n or o < len(ours) or th < len(theirs):
        end = b
        while end < n and (in_ours[end] < 0 or in_theirs[end] < 0):
            end += 1
        our_end = in_ours[end] if end < n else len(ours)
        their_end = in_theirs[end] if end < n else len(theirs)
        if end == b and our_end == o and their_end == th:  # a line all three have: step over it
            b += 1
            o += 1
            th += 1
            continue
        was = base[b:end]
        mine = ours[o:our_end]
        new = theirs[th:their_end]
        if new != was:  # the commit changed this region
            for k in range(th, their_end):
                after.mark(k, "frontier")
            if mine == was:
                tip.splice(o + shift, our_end - o, new)
                for k in range(len(new)):
                    tip.mark(o + shift + k, "done")
                shift += len(new) - (our_end - o)
                applied += 1
            elif mine != new:
                for k in range(o + shift, our_end + shift):
                    tip.mark(k, "target")
                t.note(f"Conflict: the commit turns {show(was)} into {show(new)}, but the new base has "
                       f"{show(mine)} there")
                return -1
        b = end
        o = our_end
        th = their_end
    return applied


def merge_base(h: History, a: int, b: int) -> int:
    """The nearest commit that both `a` and `b` descend from: mark every ancestor of `a`, then walk
    back from `b` to the first marked commit."""
    seen = [False] * len(h.names)
    c = a
    while c >= 0:
        seen[c] = True
        h.mark(c, "visited")
        c = h.parent[c]
    c = b
    while c >= 0 and not seen[c]:
        h.mark(c, "frontier")
        c = h.parent[c]
    if c >= 0:
        h.mark(c, "pivot")
    return c


def load(strip: TracedText, file: str) -> None:
    """Show another version of the file on a strip."""
    strip.splice(0, strip.size(), file)


def rebase(h: History, branch: int, onto: int, before: TracedText, after: TracedText, tip: TracedText,
           t: Tracer) -> int:
    """Replay the commits that `branch` has and `onto` has not on top of `onto`. Return the new tip
    of the branch, or -1 if the replay stopped at a conflict."""
    base = merge_base(h, onto, branch)
    t.set("merge base", h.names[base] if base >= 0 else "none")
    if base == onto:
        t.note(f"{h.names[branch]} already starts from {h.names[onto]}: there is nothing to replay")
        return branch
    todo: list[int] = []  # the commits to replay, oldest first
    c = branch
    while c != base:
        todo.insert(0, c)
        c = h.parent[c]
    at = onto
    for c in todo:
        h.mark(c, "active")
        t.set("replaying", h.names[c])
        load(before, h.files[h.parent[c]] if h.parent[c] >= 0 else "")
        load(after, h.files[c])
        applied = replay(before, after, tip, t)
        if applied < 0:
            h.mark(c, "target")
            return -1
        if applied == 0:
            h.mark(c, "tree")
            t.note(f"The change of {h.names[c]} is already in the new base: it is dropped")
            continue
        at = h.add(h.names[c] + "'", at, tip.to_string(), h.names[c])
        h.mark(at, "done")
        h.mark(c, "path")
        t.note(f"{h.names[at]} makes the change of {h.names[c]} on a new parent, so it is a new commit: "
               f"id {h.ids[at]}, where {h.names[c]} is {h.ids[c]}")
    return at


def merge(h: History, branch: int, onto: int, before: TracedText, after: TracedText, tip: TracedText,
          t: Tracer) -> int:
    """Merge `branch` into `onto`: one three-way merge of the two tips with the merge base as the
    base. Return the merge commit, or -1 at a conflict."""
    base = merge_base(h, onto, branch)
    t.set("merge base", h.names[base] if base >= 0 else "none")
    if base == onto or base == branch:
        t.note("One tip is an ancestor of the other: there is nothing to merge")
        return branch if base == onto else onto
    load(before, h.files[base] if base >= 0 else "")
    load(after, h.files[branch])
    if replay(before, after, tip, t) < 0:
        h.mark(branch, "target")
        return -1
    made = h.add("m", onto, tip.to_string(), "merge", branch)
    h.mark(made, "done")
    return made


def drawing(h: History, onto: int, first_new: int) -> dict:
    """The history as a picture: the line that leads to `onto`, and anything made by the run, in one
    row, and the other commits in a row below; a commit sits one column to the right of its parent."""
    count = len(h.names)
    upper = [k >= first_new for k in range(count)]
    c = onto
    while c >= 0:
        upper[c] = True
        c = h.parent[c]
    column = [0] * count
    columns = 1
    for k in range(count):
        if h.parent[k] >= 0:
            column[k] = column[h.parent[k]] + 1
        columns = max(columns, column[k] + 1)
    nodes = []
    edges = []
    for k in range(count):
        nodes.append({"label": h.names[k], "x": (2 * column[k] + 1) / (2 * columns), "y": 0.25 if upper[k] else 0.8})
        if h.parent[k] >= 0:
            edges.append([k, h.parent[k]])
        if h.other[k] >= 0:
            edges.append([k, h.other[k]])
    return {"directed": True, "nodes": nodes, "edges": edges}


def read(input: dict) -> History:
    h = History()
    for commit in input["commits"]:
        parent = h.names.index(commit["parent"]) if commit["parent"] != "" else -1
        h.add(commit["name"], parent, commit["file"], commit["name"])
    return h


def run(input: dict, t: Tracer) -> None:
    t.legend("rejected", "Not made yet")
    t.legend("visited", "Ancestor of the new base")
    t.legend("frontier", "On the branch only")
    t.legend("pivot", "Merge base")
    t.legend("active", "Being replayed")
    t.legend("done", "New commit, and the lines it changed")
    t.legend("path", "Replayed: the old commit is left behind")
    t.legend("tree", "Dropped: already in the new base")
    t.legend("target", "Conflict")
    merging = input["mode"] == "merge"
    h = read(input)
    originals = len(h.names)
    branch = h.names.index(input["branch"])
    onto = h.names.index(input["onto"])
    # A first run, not shown, finds out which commits will be made, so that the picture has a place for each.
    plan = read(input)
    quiet = Tracer.none()
    parent, commit, tip = quiet.text("parent", ""), quiet.text("commit", ""), quiet.text("tip", plan.files[onto])
    if merging:
        merge(plan, branch, onto, parent, commit, tip, quiet)
    else:
        rebase(plan, branch, onto, parent, commit, tip, quiet)
    h.picture = t.graph("history", drawing(plan, onto, originals))
    for k in range(originals, len(plan.names)):
        h.mark(k, "rejected")
    before = t.text("parent", "")
    after = t.text("commit", "")
    tip = t.text("new tip", h.files[onto])
    if merging:
        made = merge(h, branch, onto, before, after, tip, t)
        if made < 0:
            t.note("The merge stops with a conflict left to resolve by hand")
        elif made >= originals:
            t.note(f"One new commit, m, has two parents, {h.names[onto]} and {h.names[branch]}. Nothing was "
                   "rewritten: every old commit is still in the history, and the history is no longer a line")
        return
    made = rebase(h, branch, onto, before, after, tip, t)
    replayed = len(h.names) - originals
    if made < 0:
        t.note(f"The replay stops after {replayed} new commit{'s' if replayed != 1 else ''}. Someone has to "
               f"resolve the conflict and continue, or give up and go back to {h.names[branch]}")
    elif made >= originals:
        t.note(f"The branch now ends at {h.names[made]}, in one line after {h.names[onto]}, as if the work had "
               "started there. The commits are new ones; the old ones are left behind with no branch on them")
    elif made == onto:
        t.note(f"Every change of the branch is already in {h.names[onto]}: the branch now ends there")
