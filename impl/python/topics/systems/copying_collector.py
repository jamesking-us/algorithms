"""Copying collection (Cheney's algorithm): copy the objects the roots refer to into an empty
to-space, then sweep a scan pointer through to-space, copying whatever each copied object refers
to. Each copy leaves a forwarding address behind, so an object is copied once however many
pointers lead to it. What is left in from-space is garbage, and the whole space is free at once."""

from algoviz import Tracer

NULL = -1  # a pointer to nothing


class Cheney:
    """Two semispaces of words. An object is a header word holding its number of pointer fields,
    followed by the fields, each the address of another object in the same space or NULL."""

    def __init__(self, t: Tracer, objects: list, roots: list[str]) -> None:
        self.t = t
        address: dict[str, int] = {}
        at = 0
        for name, fields in objects:
            address[name] = at
            at += 1 + len(fields)
        words = []
        for name, fields in objects:
            words.append(len(fields))
            words.extend(NULL if target is None else address[target] for target in fields)
        self.from_space = t.array("from-space", words)
        self.to_space = t.array("to-space", [0] * len(words))
        self.roots = t.array("roots", [NULL if name is None else address[name] for name in roots])
        self.name_at: dict[int, str] = {}
        for name, fields in objects:
            self.name_at[address[name]] = name
            self.from_space.range(name, address[name], address[name] + len(fields))
        self.to_space.extent(0, len(words))
        self.forwarded = [False] * len(words)  # the tag that tells a forwarding address from a header
        self.free = 0  # the next free word in to-space

    def collect(self) -> int:
        """Evacuate everything reachable into to-space. Return the number of words copied."""
        for i in range(self.roots.size()):
            root = self.roots.get(i)
            if root != NULL:
                moved = self.forward(root)
                self.roots.set(i, moved)
        scan = 0
        self.to_space.pointer("scan", scan)
        while scan < self.free:
            # Between scan and free lie copied objects whose fields still point into from-space.
            fields = self.to_space.get(scan)
            for k in range(1, fields + 1):
                target = self.to_space.get(scan + k)
                if target != NULL:
                    moved = self.forward(target)
                    self.to_space.set(scan + k, moved)
            for k in range(fields + 1):
                self.to_space.mark(scan + k, "visited")
            scan += fields + 1
            self.to_space.pointer("scan", scan)
        return self.free

    def forward(self, p: int) -> int:
        """The to-space address of the object at from-space address p, copying it if this is the first visit."""
        if self.forwarded[p]:
            return self.from_space.get(p)  # copied already: its header now holds the new address
        new = self.free
        fields = self.from_space.get(p)
        self.to_space.set(new, fields)
        for k in range(1, fields + 1):
            word = self.from_space.get(p + k)
            self.to_space.set(new + k, word)
        self.free = new + fields + 1
        self.to_space.pointer("free", self.free)
        self.to_space.range(self.name_at[p], new, new + fields)
        for k in range(fields + 1):
            self.to_space.mark(new + k, "frontier")
        self.from_space.set(p, new)  # leave the forwarding address in the old header
        self.forwarded[p] = True
        self.from_space.mark(p, "done")
        return new


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Copied, fields not yet scanned")
    t.legend("visited", "Copied and scanned")
    t.legend("done", "Forwarding address")
    heap = Cheney(t, input["objects"], input["roots"])
    size = heap.from_space.size()
    copied = heap.collect()
    t.set("copied", f"{copied} of {size} words")
    t.note(f"Every reachable object is in to-space; the other {size - copied} words of from-space were garbage. The spaces now swap roles")
    heap.from_space.extent(0, size)
