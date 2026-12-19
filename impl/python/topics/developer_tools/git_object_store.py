"""Git object store: every object is kept under the hash of its own content. A blob is the content of
one file, a tree is a directory listing (names and the hashes of blobs), and a commit names one tree, its
parent commits and a message. Writing content that is already there finds the same hash and stores
nothing, so a commit that changes one file adds one blob, one tree and one commit, and shares the rest."""

from algoviz import TracedGraph, Tracer


def fnv1a(text: str) -> int:
    """32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits."""
    h = 2166136261
    for ch in text:
        h ^= ord(ch)
        h = (h * 16777619) % 4294967296
    return h


def fold16(h: int) -> int:
    """Fold a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show it."""
    return (h >> 16) ^ (h % 65536)


def hex4(h: int) -> str:
    """A 16-bit hash as four hexadecimal digits."""
    digits = "0123456789abcdef"
    out = ""
    for shift in range(12, -4, -4):
        out += digits[(h >> shift) % 16]
    return out


class Store:
    """The objects, each found by the hash of its content. With a picture, every write is shown on it."""

    def __init__(self, picture: TracedGraph | None, t: Tracer) -> None:
        self.hashes: list[int] = []
        self.contents: list[str] = []
        self.links: list[tuple[int, int, str]] = []  # object, the object it names, and under which name
        self.touched: list[int] = []  # the objects the commit being made has written or found
        self.found = 0  # how many writes found their object already stored
        self.picture = picture
        self.t = t

    def put(self, content: str) -> int:
        """Store this content under its hash, unless an object with that hash is already there. Return
        the object's number."""
        h = fold16(fnv1a(content))
        self.t.set("content", content)
        self.t.set("hash", hex4(h))
        for k in range(len(self.hashes)):
            if self.hashes[k] == h:
                self.found += 1
                self.show(k, "path")
                return k
        self.hashes.append(h)
        self.contents.append(content)
        self.show(len(self.hashes) - 1, "done")
        return len(self.hashes) - 1

    def link(self, source: int, target: int, name: str) -> None:
        """Record that object `source` names object `target`. This is already said by the content of
        `source`; the list is kept for the picture."""
        self.links.append((source, target, name))
        if self.picture is not None:
            self.picture.mark_edge(source, target, "visited")
            self.picture.label_edge(source, target, name)

    def show(self, k: int, state: str) -> None:
        self.touched.append(k)
        if self.picture is not None:
            self.picture.mark_node(k, state)

    def settle(self) -> None:
        """The commit is made: what it wrote or found is now simply in the store."""
        if self.picture is not None:
            for k in self.touched:
                self.picture.mark_node(k, "visited")
        self.touched = []


def by_name(files: list[tuple[str, str]]) -> list[tuple[str, str]]:
    """The files in order of name (an insertion sort), so that one directory always gives one listing."""
    ordered = list(files)
    for i in range(1, len(ordered)):
        j = i
        while j > 0 and ordered[j][0] < ordered[j - 1][0]:
            ordered[j], ordered[j - 1] = ordered[j - 1], ordered[j]
            j -= 1
    return ordered


def commit(store: Store, message: str, files: list[tuple[str, str]], parents: list[int]) -> int:
    """Write a snapshot: a blob for each file, a tree that lists them, and a commit that names the tree
    and the parent commits. Return the commit object's number."""
    listing = "tree"
    names: list[str] = []  # for each different blob in the tree, the file names it is listed under
    blobs: list[int] = []
    for name, content in by_name(files):
        blob = store.put("blob " + content)
        listing += " " + name + "=" + hex4(store.hashes[blob])
        if blob in blobs:
            names[blobs.index(blob)] += ", " + name  # two files with the same content are one blob
        else:
            blobs.append(blob)
            names.append(name)
    stored = len(store.hashes)
    tree = store.put(listing)
    if tree == stored:  # a new tree
        for k in range(len(blobs)):
            store.link(tree, blobs[k], names[k])
    text = "commit " + message + " tree=" + hex4(store.hashes[tree])
    for parent in parents:
        text += " parent=" + hex4(store.hashes[parent])
    stored = len(store.hashes)
    made = store.put(text)
    if made == stored:
        store.link(made, tree, "tree")
        for parent in parents:
            store.link(made, parent, "parent")
    return made


def play(history: list[dict], store: Store, t: Tracer) -> list[int]:
    """Make every commit of the history, in order. Return the object number of each commit."""
    made: list[int] = []
    names = [step["name"] for step in history]
    for step in history:
        files = [(file[0], file[1]) for file in step["files"]]
        parents = [made[names.index(parent)] for parent in step["parents"]]
        before = len(store.hashes)
        found = store.found
        t.set("commit", step["name"])
        made.append(commit(store, step["name"], files, parents))
        t.set("objects stored", len(store.hashes))
        wrote = len(store.hashes) - before
        if store.found > found:
            t.note(f"{step['name']} wrote {wrote} new object{'s' if wrote != 1 else ''} and found "
                   f"{store.found - found} already stored")
        else:
            t.note(f"{step['name']} wrote {wrote} new objects: nothing it needed was stored yet")
        store.settle()
    return made


def drawing(history: list[dict], plan: Store, commits: list[int]) -> dict:
    """Where each object goes in the picture: commits in a row at the top, the tree of each under its
    first commit, blobs along the bottom."""
    count = len(plan.hashes)
    x = [0.0] * count
    y = [0.0] * count
    is_commit = [False] * count
    is_tree = [False] * count
    for i in range(len(commits)):
        is_commit[commits[i]] = True
        x[commits[i]] = (2 * i + 1) / (2 * len(commits))
        y[commits[i]] = 0.08 if history[i]["branch"] == "main" else 0.3
    for source, target, name in plan.links:
        if name == "tree" and not is_tree[target]:
            is_tree[target] = True
            x[target] = x[source]
            y[target] = 0.62
    blobs = count - len(commits) - sum(1 for k in range(count) if is_tree[k])
    seen = 0
    for k in range(count):
        if not is_commit[k] and not is_tree[k]:
            x[k] = (2 * seen + 1) / (2 * blobs)
            y[k] = 0.94
            seen += 1
    nodes = [{"label": hex4(plan.hashes[k]), "x": x[k], "y": y[k]} for k in range(count)]
    edges = [[source, target] for source, target, _ in plan.links]
    return {"directed": True, "nodes": nodes, "edges": edges}


def run(input: dict, t: Tracer) -> None:
    t.legend("rejected", "Not written yet")
    t.legend("done", "Written by this commit")
    t.legend("path", "Already stored: found by its hash, not written again")
    t.legend("visited", "In the store")
    history = input["commits"]
    # A first run, not shown, finds out which objects there will be, so that the picture has a place for each.
    plan = Store(None, Tracer.none())
    commits = play(history, plan, Tracer.none())
    picture = t.graph("objects", drawing(history, plan, commits))
    for k in range(picture.size()):
        picture.mark_node(k, "rejected")
    store = Store(picture, t)
    play(history, store, t)
    whole = sum(2 + len(step["files"]) for step in history)
    t.note(f"{len(history)} snapshot{'s' if len(history) != 1 else ''} stored whole would be {whole} objects. "
           f"Stored by content they are {len(store.hashes)}")
