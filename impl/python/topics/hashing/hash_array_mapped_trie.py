"""Hash array mapped trie: a persistent map. A key's hash is used two bits at a time, one pair per
level of the tree, to choose one of four slots. A node stores only the children it has, in slot order,
and a four-bit bitmap that says which slots those are: the child for a slot is found by counting the
filled slots before it. Nodes are never changed. An insert copies the nodes on one path from the root
and shares everything else, so an older version stays valid for as long as its root is kept."""

from algoviz import TracedNode, Tracer

BITS = 2  # hash bits used per level
FAN = 4  # slots per node: two bits choose one of four
LEVELS = 4  # the 8-bit hash is used up after four levels
BRANCH, LEAF, CLASH = range(3)  # the kinds of node


def fnv1a(text: str) -> int:
    """The 32-bit FNV-1a hash of an ASCII string."""
    h = 2166136261
    for ch in text:
        h ^= ord(ch)
        h = h * 16777619 % 4294967296
    return h


def short_hash(key: str) -> int:
    """The low eight bits of the hash: short, so that a path can be read and full collisions are easy to find."""
    return fnv1a(key) % 256


def slot_of(h: int, level: int) -> int:
    """The two bits of the hash that choose a slot at this level: the lowest pair at the root."""
    return (h >> (BITS * level)) % FAN


def popcount(bits: int) -> int:
    """How many bits are 1."""
    count = 0
    while bits > 0:
        count += bits % 2
        bits //= 2
    return count


def bitmap_text(bitmap: int) -> str:
    """The bitmap as four digits, slot 0 on the left, in the order the children are drawn."""
    return "".join("1" if bitmap >> slot & 1 else "0" for slot in range(FAN))


def slots_text(h: int) -> str:
    """The slots a hash chooses, level by level."""
    return "-".join(str(slot_of(h, level)) for level in range(LEVELS))


class Hamt:
    """A map from short strings to integers, with every saved version still readable."""

    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.nodes = t.nodes("trie", "tree")
        self.kind: list[int] = []  # by node number
        self.bitmap: list[int] = []
        self.key: list[str] = []
        self.marked: list[TracedNode] = []
        self.saved: list[TracedNode] = []  # the roots of the versions that are kept
        self.root = self.branch(0, [])
        self.nodes.pointer("root", self.root)

    def register(self, node: TracedNode, kind: int, bitmap: int, key: str) -> TracedNode:
        self.kind.append(kind)
        self.bitmap.append(bitmap)
        self.key.append(key)
        self.mark(node, "frontier")
        return node

    def branch(self, bitmap: int, children: list[TracedNode]) -> TracedNode:
        """A new node with a child for each 1 in the bitmap, in slot order."""
        node = self.nodes.create(bitmap, bitmap_text(bitmap))
        node.set_children(children)
        return self.register(node, BRANCH, bitmap, "")

    def leaf(self, key: str, value: int) -> TracedNode:
        node = self.nodes.create(value, key)
        node.note(str(value))
        return self.register(node, LEAF, 0, key)

    def clash(self, entries: list[TracedNode]) -> TracedNode:
        """A node for keys whose whole hashes are equal: a plain list, searched key by key."""
        node = self.nodes.create(0, "same")
        node.set_children(entries)
        return self.register(node, CLASH, 0, "")

    # -- insert --------------------------------------------------------------------

    def insert(self, key: str, value: int) -> None:
        """Make a new version in which the key maps to the value. The old root is untouched."""
        self.clear_marks()
        old = self.root
        first_new = len(self.kind)  # nodes numbered from here on are made by this insert
        self.root = self.put(old, key, value, short_hash(key), 0)
        self.nodes.pointer("root", self.root)
        self.release(old)
        if old in self.saved:
            for copy in list(self.marked):
                for child in copy.children():
                    if child.id < first_new:
                        self.mark(child, "tree")  # the old version has this subtree too

    def put(self, node: TracedNode, key: str, value: int, h: int, level: int) -> TracedNode:
        """A copy of the branch `node`, which is at `level`, with the key added or replaced below it."""
        bitmap = self.bitmap[node.id]
        bit = 1 << slot_of(h, level)
        index = popcount(bitmap & (bit - 1))  # the filled slots before this one
        children = node.children()
        if bitmap & bit == 0:
            children.insert(index, self.leaf(key, value))
            return self.branch(bitmap | bit, children)
        child = children[index]
        if self.kind[child.id] == BRANCH:
            children[index] = self.put(child, key, value, h, level + 1)
        elif self.kind[child.id] == LEAF:
            if self.key[child.id] == key:
                children[index] = self.leaf(key, value)
            else:
                children[index] = self.split(child, self.leaf(key, value), level + 1)
        else:
            entries = [entry for entry in child.children() if self.key[entry.id] != key]
            entries.append(self.leaf(key, value))
            children[index] = self.clash(entries)
        return self.branch(bitmap, children)

    def split(self, old: TracedNode, new: TracedNode, level: int) -> TracedNode:
        """A subtree for two leaves whose hashes agree on every level above `level`: branch until they part."""
        if level == LEVELS:
            return self.clash([old, new])
        a = slot_of(short_hash(self.key[old.id]), level)
        b = slot_of(short_hash(self.key[new.id]), level)
        if a == b:
            return self.branch(1 << a, [self.split(old, new, level + 1)])
        return self.branch((1 << a) | (1 << b), [old, new] if a < b else [new, old])

    # -- versions ------------------------------------------------------------------

    def save(self) -> int:
        """Keep the current version. Returns its number, counting from 1."""
        self.saved.append(self.root)
        self.nodes.pointer(f"v{len(self.saved)}", self.root)
        return len(self.saved)

    def reach(self, node: TracedNode, live: list[bool]) -> None:
        if not live[node.id]:
            live[node.id] = True
            for child in node.children():
                self.reach(child, live)

    def release(self, old: TracedNode) -> None:
        """Free the nodes of a replaced root that no kept version and no newer root can reach."""
        live = [False] * len(self.kind)
        self.reach(self.root, live)
        for root in self.saved:
            self.reach(root, live)
        self.sweep(old, live)

    def sweep(self, node: TracedNode, live: list[bool]) -> None:
        if not live[node.id]:
            live[node.id] = True  # freed: not to be visited again
            self.nodes.free(node)
            for child in node.children():
                self.sweep(child, live)

    # -- lookup --------------------------------------------------------------------

    def get(self, key: str, version: int = 0) -> int | None:
        """The value of the key in a saved version, or in the current one (version 0). None if it has none."""
        self.clear_marks()
        h = short_hash(key)
        node = self.root if version == 0 else self.saved[version - 1]
        level = 0
        while self.kind[node.id] == BRANCH:
            self.nodes.pointer("cur", node)
            slot = slot_of(h, level)
            bitmap = self.bitmap[node.id]
            bit = 1 << slot
            if bitmap & bit == 0:
                self.mark(node, "target")
                self.t.note(f"Slot {slot} of bitmap {bitmap_text(bitmap)} is 0: no key whose hash goes this way is stored")
                self.nodes.drop("cur")
                return None
            index = popcount(bitmap & (bit - 1))
            self.t.note(f"Slot {slot} of bitmap {bitmap_text(bitmap)} is 1, with {index} filled before it: follow child {index}")
            node = node.child_at(index)
            level += 1
        self.nodes.pointer("cur", node)
        entries = [node] if self.kind[node.id] == LEAF else node.children()
        found = None
        for entry in entries:
            if found is None and self.key[entry.id] == key:
                self.mark(entry, "path")
                found = entry.value
        if found is None:
            self.mark(node, "target")
            self.t.note(f'The hash leads here, but the key stored here is not "{key}"')
        self.nodes.drop("cur")
        return found

    # -- marks ---------------------------------------------------------------------

    def mark(self, node: TracedNode, state: str) -> None:
        node.mark(state)
        self.marked.append(node)

    def clear_marks(self) -> None:
        for node in self.marked:
            node.mark("idle")
        self.marked = []


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "New node")
    t.legend("tree", "Shared with the saved version")
    t.legend("path", "Found")
    t.legend("target", "Miss decided here")
    hamt = Hamt(t)
    for operation in input["operations"]:
        if operation[0] == "insert":
            key, value = operation[1], operation[2]
            t.note(f'Insert "{key}" = {value}. Its hash chooses slots {slots_text(short_hash(key))}, one per level')
            hamt.insert(key, value)
        elif operation[0] == "save":
            version = hamt.save()
            t.note(f"Keep this version as v{version}: from now on its nodes may be shared but never changed or freed")
        elif operation[0] == "get":
            key = operation[1]
            version = operation[2] if len(operation) > 2 else 0
            where = f"v{version}" if version > 0 else "the current version"
            t.note(f'Look up "{key}" in {where}. Its hash chooses slots {slots_text(short_hash(key))}')
            value = hamt.get(key, version)
            t.set(f'"{key}" in {where}', "none" if value is None else value)
