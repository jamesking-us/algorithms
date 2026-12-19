"""Snapshots and rewind: an agent's workspace of files is kept as a tree whose nodes are never changed
once made. Writing a file makes a new leaf and new copies of the directories on the path up to the
root, and everything else is shared with the tree before. A snapshot is then just a pointer to a root:
taking one before each step costs nothing, rewinding is moving a pointer back, and two attempts can
branch from the same snapshot. What a step does outside the workspace, such as sending a message, is
not in the tree and no rewind brings it back. The steps are scripted; no agent runs here."""

from algoviz import TracedGrid, TracedNode, TracedNodes, Tracer

FILES, COPIED, FULL = 0, 1, 2  # the columns of the cost table


class Entry:
    """A file or a directory in one or more versions of the workspace. Never changed once the step
    that made it is over."""

    def __init__(self, name: str, version: int, children: "list[Entry] | None", made_in: int, node: TracedNode) -> None:
        self.name = name
        self.version = version  # of a file's content; 0 for a directory
        self.children = children  # None for a file
        self.made_in = made_in  # the step that made this entry
        self.node = node  # its picture


class Workspace:
    def __init__(self, t: Tracer, spec: dict) -> None:
        self.t = t
        self.nodes: TracedNodes = t.nodes("workspace", "tree")
        self.all: list[Entry] = []  # every entry that still exists, in the order made
        self.step = 0
        self.fresh: list[Entry] = []  # the entries the last step made
        self.current = self._build(spec)
        self.snapshots: list[Entry] = []
        self.nodes.pointer("head", self.current.node)

    def _make(self, name: str, version: int, children: "list[Entry] | None") -> Entry:
        entry = Entry(name, version, children, self.step, self.nodes.create(version, name))
        if children is not None:
            entry.node.set_children([child.node for child in children])
        self.all.append(entry)
        return entry

    def _build(self, spec: dict) -> Entry:
        if "children" not in spec:
            return self._make(spec["name"], 1, None)
        return self._make(spec["name"], 0, [self._build(child) for child in spec["children"]])

    def count(self, entry: Entry) -> int:
        """The number of entries in the tree under `entry`: what a full copy would have to make."""
        if entry.children is None:
            return 1
        return 1 + sum(self.count(child) for child in entry.children)

    def snapshot(self) -> int:
        """Remember the current tree. Nothing is copied: a snapshot is its root. Returns its number;
        if nothing has changed since the last snapshot, that one is returned."""
        for k in range(len(self.snapshots)):
            if self.snapshots[k] is self.current:
                return k
        self.snapshots.append(self.current)
        self.current.node.note(f"s{len(self.snapshots) - 1}")
        return len(self.snapshots) - 1

    def begin_step(self) -> None:
        for entry in self.fresh:
            entry.node.mark("idle")
        self.fresh = []
        self.step += 1

    def write(self, path: list[str]) -> None:
        """Give the file at `path` new content, in a new version of the tree."""
        root = self._write(self.current, path, 0)
        if root is not self.current:
            self.current = root
            self.nodes.pointer("head", root.node)

    def _write(self, entry: Entry, path: list[str], depth: int) -> Entry:
        """A version of `entry` in which the file at path[depth:] is new. Entries this step has already
        made are its own to change; anything older is copied, sharing all its other children."""
        if depth == len(path):
            leaf = self._make(entry.name, entry.version + 1, None)
            leaf.node.note(f"v{leaf.version}")
            self._fresh(leaf)
            return leaf
        k = 0
        while entry.children[k].name != path[depth]:
            k += 1
        changed = self._write(entry.children[k], path, depth + 1)
        if entry.made_in == self.step:
            if changed is not entry.children[k]:
                entry.children[k] = changed
                entry.node.set_children([child.node for child in entry.children])
            return entry
        children = list(entry.children)
        children[k] = changed
        copy = self._make(entry.name, 0, children)
        self._fresh(copy)
        return copy

    def _fresh(self, entry: Entry) -> None:
        entry.node.mark("frontier")
        self.fresh.append(entry)

    def rewind(self, snapshot: int) -> int:
        """Go back to a snapshot: move the pointer. Entries that no snapshot and no current tree
        reaches any more are released. Returns how many were."""
        self.current = self.snapshots[snapshot]
        self.nodes.pointer("head", self.current.node)
        reached: list[Entry] = []
        for root in self.snapshots:
            self._reach(root, reached)
        kept: list[Entry] = []
        released = 0
        for entry in self.all:
            if any(entry is other for other in reached):
                kept.append(entry)
            else:
                self.nodes.free(entry.node)
                released += 1
        self.all = kept
        self.fresh = [entry for entry in self.fresh if any(entry is other for other in kept)]
        return released

    def _reach(self, entry: Entry, reached: list[Entry]) -> None:
        if any(entry is other for other in reached):
            return
        reached.append(entry)
        if entry.children is not None:
            for child in entry.children:
                self._reach(child, reached)

    def files(self, entry: Entry, path: str, found: list[tuple[str, int]]) -> None:
        """Every file under `entry` with the version of its content, untraced."""
        if entry.children is None:
            found.append((path, entry.version))
            return
        for child in entry.children:
            self.files(child, child.name if path == "" else f"{path}/{child.name}", found)


def run_steps(workspace: Workspace, steps: list[dict], cost: TracedGrid, outbox: TracedGrid | None,
              t: Tracer) -> tuple[int, int]:
    """Carry out the scripted steps. Return the entries copied in all and what full copies would have
    cost."""
    copied_total = 0
    full_total = 0
    sent_rows: list[int] = []  # rows of the outbox
    sent_after: list[int] = []  # the snapshot each message was sent after
    shown = 0  # the number of snapshots last shown
    for step in steps:
        kind = step["do"]
        if kind == "rewind":
            if step["keep"]:
                kept = workspace.snapshot()
                t.note(f"Keep this attempt as snapshot s{kept}, then go back to s{step['to']} to try another way")
                shown = len(workspace.snapshots)
                t.set("snapshots", shown)
            released = workspace.rewind(step["to"])
            if not step["keep"]:
                t.note(f"Rewind to s{step['to']}: the pointer moves back, and the {released} entries only the "
                       f"abandoned step made are released")
            still_sent = 0
            for k in range(len(sent_rows)):
                if sent_after[k] >= step["to"] and outbox is not None:
                    outbox.mark(sent_rows[k], 0, "target")
                    still_sent += 1
            if still_sent > 0:
                t.note("What was sent after that snapshot is not in the tree: the rewind restores every file and "
                       "leaves the message sent")
            continue
        before = workspace.snapshot()
        if len(workspace.snapshots) != shown:
            shown = len(workspace.snapshots)
            t.set("snapshots", shown)
        workspace.begin_step()
        if kind == "send" and outbox is not None:
            row = outbox.add_row(step["text"])
            outbox.set(row, 0, workspace.step)
            sent_rows.append(row)
            sent_after.append(before)
            continue
        full = workspace.count(workspace.current)
        for path in step["paths"]:
            workspace.write(path.split("/"))
        copied = len(workspace.fresh)
        row = cost.add_row(f"step {workspace.step}: {step['what']}")
        cost.set(row, FILES, len(step["paths"]))
        cost.set(row, COPIED, copied)
        cost.set(row, FULL, full)
        copied_total += copied
        full_total += full
        if copied == full:
            t.note(f"Every file changed, so every directory above them is copied too: {copied} new entries, the "
                   f"same as a full copy. Nothing is shared with the snapshot")
    return copied_total, full_total


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "New in this step")
    t.legend("target", "Outside the workspace: a rewind cannot undo it")
    workspace = Workspace(t, input["workspace"])
    cost = t.table("cost", [], ["files written", "entries copied", "full copy"])
    sends = any(step["do"] == "send" for step in input["steps"])
    outbox = t.table("sent messages", [], ["step"]) if sends else None
    copied, full = run_steps(workspace, input["steps"], cost, outbox, t)
    t.set("entries copied in all", copied)
    t.set("full copies would be", full)
    files: list[tuple[str, int]] = []
    workspace.files(workspace.current, "", files)
    changed = [f"{path} v{version}" for path, version in files if version > 1]
    versions = list(workspace.snapshots)
    if not any(root is workspace.current for root in versions):
        versions.append(workspace.current)
    held = sum(workspace.count(root) for root in versions)
    t.note(f"The workspace ends with {', '.join(changed) if changed else 'every file as it began'}. The "
           f"{len(versions)} versions still kept (the snapshots and the workspace as it is now) are held in "
           f"{len(workspace.all)} entries; as separate copies they would take {held}")
