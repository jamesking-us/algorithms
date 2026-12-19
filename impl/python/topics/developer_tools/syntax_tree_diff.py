"""Syntax-tree diff: compare two versions of a program as trees, not as lines. First match what did
not change: going down from the root of the old tree, a subtree that occurs unchanged in the new tree is
matched whole, found by its hash. Then, going up from the leaves, match each remaining node with the
node of the same kind that shares the largest part of its children. What the matching leaves over is
the edit script: an unmatched node is an insert or a delete, a matched node with another name is an
update, and a matched node in another place is a move."""

from algoviz import TracedGrid, TracedNode, TracedNodes, Tracer


def fnv1a(text: str) -> int:
    """32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits."""
    h = 2166136261
    for ch in text:
        h ^= ord(ch)
        h = (h * 16777619) % 4294967296
    return h


class Tree:
    """A syntax tree. Each node has a kind (a call, a name, an assignment), a name that may be empty,
    and children in order. The hash of a node covers its whole subtree."""

    def __init__(self, spec: list) -> None:
        self.parent = [node[0] for node in spec]  # every parent comes before its children
        self.kind = [node[1] for node in spec]
        self.name = [node[2] for node in spec]
        self.children: list[list[int]] = [[] for _ in spec]
        for k in range(1, len(spec)):
            self.children[self.parent[k]].append(k)
        self.hash = [0] * len(spec)
        for k in range(len(spec) - 1, -1, -1):
            text = self.kind[k] + ":" + self.name[k]
            for child in self.children[k]:
                text += "," + str(self.hash[child])
            self.hash[k] = fnv1a(text)

    def size(self) -> int:
        return len(self.parent)

    def label(self, k: int) -> str:
        return self.name[k] if self.name[k] != "" else self.kind[k]


def draw(tree: Tree, nodes: TracedNodes) -> list[TracedNode]:
    picture = [nodes.create(k, tree.label(k)) for k in range(tree.size())]
    for k in range(tree.size()):
        if tree.children[k]:
            picture[k].set_children([picture[child] for child in tree.children[k]])
    return picture


class Diff:
    def __init__(self, old: Tree, new: Tree, old_picture: list[TracedNode], new_picture: list[TracedNode],
                 script: TracedGrid) -> None:
        self.old = old
        self.new = new
        self.old_picture = old_picture
        self.new_picture = new_picture
        self.script = script
        self.to_new = [-1] * old.size()  # the new node each old node is matched with, or -1
        self.to_old = [-1] * new.size()
        self.edits: list[tuple[str, int, int]] = []  # (what, old node or -1, new node or -1)

    def pair(self, a: int, b: int, state: str) -> None:
        self.to_new[a] = b
        self.to_old[b] = a
        self.old_picture[a].mark(state)
        self.new_picture[b].mark(state)

    def pair_subtrees(self, a: int, b: int) -> None:
        """Two identical subtrees: every node is matched with the node in the same place."""
        self.pair(a, b, "done")
        for i in range(len(self.old.children[a])):
            self.pair_subtrees(self.old.children[a][i], self.new.children[b][i])

    def untouched(self, b: int) -> bool:
        """Is nothing in the subtree of new node b matched yet?"""
        return self.to_old[b] < 0 and all(self.untouched(child) for child in self.new.children[b])

    def top_down(self, a: int) -> None:
        """Match the subtree of old node a whole if the new tree holds the same subtree, and look
        inside it if not. A single leaf says too little to be matched this way, unless it is the root."""
        if self.old.children[a] or self.old.parent[a] < 0:
            for b in range(self.new.size()):
                if self.new.hash[b] == self.old.hash[a] and self.untouched(b):
                    self.pair_subtrees(a, b)
                    return
        for child in self.old.children[a]:
            self.top_down(child)

    def common(self, a: int, b: int) -> int:
        """How many children of old node a have a counterpart among the children of new node b: the
        child they are matched with, or an identical leaf that is still free."""
        taken = [False] * len(self.new.children[b])
        count = 0
        for child in self.old.children[a]:
            if self.to_new[child] >= 0:
                if self.new.parent[self.to_new[child]] == b:
                    count += 1
                continue
            for j in range(len(self.new.children[b])):
                other = self.new.children[b][j]
                if not taken[j] and self.to_old[other] < 0 and self.new.hash[other] == self.old.hash[child]:
                    taken[j] = True
                    count += 1
                    break
        return count

    def adopt(self, a: int, b: int) -> None:
        """Nodes a and b are matched. Pair off their children that are still free: first the identical
        ones, then those of the same kind, in order, and so on down. A pair that is not identical will
        show up as an update."""
        for exact in (True, False):
            for child in self.old.children[a]:
                if self.to_new[child] >= 0:
                    continue
                for other in self.new.children[b]:
                    if self.to_old[other] >= 0 or self.new.kind[other] != self.old.kind[child]:
                        continue
                    if exact and self.new.hash[other] != self.old.hash[child]:
                        continue
                    self.pair(child, other, "visited")
                    self.adopt(child, other)
                    break

    def bottom_up(self, a: int) -> None:
        """After its children, match old node a with the free new node of the same kind that shares
        the largest part of its children, if that is at least half."""
        for child in self.old.children[a]:
            self.bottom_up(child)
        if self.to_new[a] >= 0 or not self.old.children[a]:
            return
        mine = len(self.old.children[a])
        best = -1
        best_common = 0
        for b in range(self.new.size()):
            if self.to_old[b] >= 0 or self.new.kind[b] != self.old.kind[a]:
                continue
            shared = self.common(a, b)
            theirs = len(self.new.children[b])
            # the share is 2 * shared / (mine + theirs); compare two shares without dividing
            if 4 * shared >= mine + theirs and (
                    best < 0 or shared * (mine + len(self.new.children[best])) > best_common * (mine + theirs)):
                best = b
                best_common = shared
        if best >= 0:
            self.pair(a, best, "visited")
            self.adopt(a, best)

    def stay(self, a: int, b: int) -> list[bool]:
        """Which children of new node b can stay where they are: of those that were children of old
        node a, a longest run that is still in its old order. The others have to be moved."""
        kids = self.new.children[b]
        was = [-1] * len(kids)  # the place each child had among the children of a, or -1
        for j in range(len(kids)):
            partner = self.to_old[kids[j]]
            if a >= 0 and partner >= 0 and self.old.parent[partner] == a:
                was[j] = self.old.children[a].index(partner)
        longest = [0] * len(kids)  # the longest rising run that ends at child j
        before = [-1] * len(kids)
        end = -1
        for j in range(len(kids)):
            if was[j] < 0:
                continue
            longest[j] = 1
            for i in range(j):
                if was[i] >= 0 and was[i] < was[j] and longest[i] + 1 > longest[j]:
                    longest[j] = longest[i] + 1
                    before[j] = i
            if end < 0 or longest[j] > longest[end]:
                end = j
        keep = [False] * len(kids)
        while end >= 0:
            keep[end] = True
            end = before[end]
        return keep

    def edit(self, what: str, a: int, b: int, text: str, state: str) -> None:
        self.edits.append((what, a, b))
        if a >= 0:
            self.old_picture[a].mark(state)
        if b >= 0:
            self.new_picture[b].mark(state)
        row = self.script.add_row(text)
        self.script.set(row, 0, len(self.edits))

    def describe(self, b: int, stays: bool) -> None:
        """Write the edits that produce new node b and everything below it."""
        a = self.to_old[b]
        if a < 0:
            self.edit("insert", -1, b, "insert " + self.new.label(b), "target")
        else:
            if self.old.name[a] != self.new.name[b]:
                self.edit("update", a, b, "update " + self.old.label(a) + " to " + self.new.label(b), "path")
            if not stays:
                self.edit("move", a, b, "move " + self.new.label(b), "frontier")
        keep = self.stay(a, b)
        for j in range(len(self.new.children[b])):
            self.describe(self.new.children[b][j], keep[j])

    def remove(self, a: int) -> None:
        """Delete what is left of the old tree: the nodes nothing was matched with, children first."""
        for child in self.old.children[a]:
            self.remove(child)
        if self.to_new[a] < 0:
            self.edit("delete", a, -1, "delete " + self.old.label(a), "target")

    def run(self) -> list[tuple[str, int, int]]:
        self.top_down(0)
        self.bottom_up(0)
        self.describe(0, self.to_old[0] == 0)
        self.remove(0)
        return self.edits


def common_lines(a: list[str], b: list[str]) -> int:
    """The length of a longest common subsequence of two lists of lines: what a line diff keeps."""
    longest = [[0] * (len(b) + 1) for _ in range(len(a) + 1)]
    for i in range(len(a) - 1, -1, -1):
        for j in range(len(b) - 1, -1, -1):
            if a[i] == b[j]:
                longest[i][j] = longest[i + 1][j + 1] + 1
            else:
                longest[i][j] = max(longest[i + 1][j], longest[i][j + 1])
    return longest[0][0]


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Matched: an identical subtree")
    t.legend("visited", "Matched: same kind, enough children in common")
    t.legend("path", "Update: same node, new name")
    t.legend("frontier", "Move: same node, new place")
    t.legend("target", "Inserted or deleted")
    old = Tree(input["old"])
    new = Tree(input["new"])
    old_picture = draw(old, t.nodes("old tree", "tree"))
    new_picture = draw(new, t.nodes("new tree", "tree"))
    script = t.table("edit script", [], ["step"])
    edits = Diff(old, new, old_picture, new_picture, script).run()
    kept = common_lines(input["old_lines"], input["new_lines"])
    removed = len(input["old_lines"]) - kept
    added = len(input["new_lines"]) - kept
    t.set("tree diff: edits", len(edits))
    t.set("line diff: lines removed", removed)
    t.set("line diff: lines added", added)
    if not edits:
        t.note("The trees are the same: nothing to do")
    elif all(what == "insert" or what == "delete" for what, _, _ in edits) and len(edits) == old.size() + new.size():
        t.note(f"Nothing could be matched: the tree diff deletes all {old.size()} old nodes and inserts all "
               f"{new.size()} new ones, and says no more than the line diff does")
    else:
        t.note(f"The tree diff is {len(edits)} edit{'s' if len(edits) != 1 else ''}. A line diff of the same "
               f"change removes {removed} line{'s' if removed != 1 else ''} and adds {added}")
