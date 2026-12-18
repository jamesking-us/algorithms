"""Merkle tree sync: two machines each hold a copy of the same set of files and want to find the files
that differ without sending them all. Each side summarises its copy as a tree of hashes: a leaf is the
hash of one file, and every node above is the hash of its two children. Compare the roots; where two
hashes are equal everything below is equal and is skipped, and where they differ the comparison moves
down to the children, until it reaches the files that differ."""

from algoviz import TracedNode, TracedNodes, Tracer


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


class HashTree:
    """A hash tree over the slots of a fixed list of file names. The shape depends only on the number
    of names, so two machines that agree on the names build trees whose nodes correspond one to one.
    Nodes are numbered in the order they are finished: children before their parent, the root last."""

    def __init__(self, names: list[str], contents: list[str]) -> None:
        self.hash: list[int] = []
        self.left: list[int] = []  # the children of each node, or -1 for a leaf
        self.right: list[int] = []
        self.file: list[int] = []  # the first file under each node: for a leaf, its own
        self.root = self.build(names, contents, 0, len(names))

    def build(self, names: list[str], contents: list[str], first: int, count: int) -> int:
        """Build the subtree over `count` files starting at file `first`. Return its top node."""
        if count == 1:
            # A leaf hashes the name with the content; a file that is absent has empty content.
            return self.add(fold16(fnv1a(names[first] + "=" + contents[first])), -1, -1, first)
        half = (count + 1) // 2
        left = self.build(names, contents, first, half)
        right = self.build(names, contents, first + half, count - half)
        return self.add(fold16(fnv1a(hex4(self.hash[left]) + hex4(self.hash[right]))), left, right, first)

    def add(self, h: int, left: int, right: int, file: int) -> int:
        self.hash.append(h)
        self.left.append(left)
        self.right.append(right)
        self.file.append(file)
        return len(self.hash) - 1


def draw(tree: HashTree, names: list[str], nodes: TracedNodes) -> list[TracedNode]:
    """Draw a tree: one traced node per tree node, showing its hash, with the file name under a leaf."""
    picture: list[TracedNode] = []
    for k in range(len(tree.hash)):
        node = nodes.create(tree.hash[k], hex4(tree.hash[k]))
        if tree.left[k] < 0:
            node.note(names[tree.file[k]])
        else:
            node.left = picture[tree.left[k]]
            node.right = picture[tree.right[k]]
        picture.append(node)
    return picture


class Sync:
    def __init__(self, ours: HashTree, theirs: HashTree, picture: list[TracedNode], t: Tracer) -> None:
        self.ours = ours
        self.theirs = theirs
        self.picture = picture
        self.t = t
        self.compared = 0  # how many hashes have been asked for and compared
        self.differing: list[int] = []  # the files found to differ

    def compare(self, node: int) -> None:
        """Compare one node of our tree with the same node of theirs, and go down only if they differ."""
        mine = self.picture[node].value
        yours = self.theirs.hash[node]  # in a real sync this is one request to the other machine
        self.compared += 1
        self.t.set("their hash", hex4(yours))
        self.t.set("hashes compared", self.compared)
        if mine == yours:
            self.picture[node].mark("done")  # everything below is the same: skip it
        elif self.ours.left[node] < 0:
            self.picture[node].mark("target")
            self.differing.append(self.ours.file[node])
        else:
            self.picture[node].mark("path")
            self.compare(self.ours.left[node])
            self.compare(self.ours.right[node])


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Same hash: skip everything below")
    t.legend("path", "Hashes differ: look below")
    t.legend("target", "This file differs")
    names = input["names"]
    ours = HashTree(names, input["ours"])
    theirs = HashTree(names, input["theirs"])
    picture = draw(ours, names, t.nodes("our tree", "tree"))
    sync = Sync(ours, theirs, picture, t)
    sync.compare(ours.root)
    files = len(names)
    if not sync.differing:
        t.note(f"The roots are equal, so all {files} files are: one comparison instead of {files}")
        return
    for file in sync.differing:
        if input["ours"][file] == "":
            t.note(f"File {names[file]} exists only on their side: fetch it")
        elif input["theirs"][file] == "":
            t.note(f"File {names[file]} exists only on our side: send it")
    found = ", ".join(names[file] for file in sync.differing)
    t.note(f"{sync.compared} hashes compared to find {len(sync.differing)} of {files} files that differ ({found}). "
           f"Comparing the hash of every file takes {files}")
