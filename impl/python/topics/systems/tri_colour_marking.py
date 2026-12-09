"""Tri-colour incremental marking: the collector marks a few objects at a time while the program
(the mutator) keeps running. White objects are not reached yet, grey ones are reached but their
fields are not yet scanned, and black ones are done. A write barrier stops the mutator from hiding
a white object behind a black one, where the collector would never look."""

from algoviz import Tracer
from algoviz.tracer import TracedNode

WHITE, GREY, BLACK = 0, 1, 2


class Collector:
    """An object graph, its roots and the collector's colours, with the grey objects in a worklist."""

    def __init__(self, t: Tracer, barrier: str) -> None:
        self.t = t
        self.barrier = barrier  # "none", "insertion" (Dijkstra) or "deletion" (Yuasa)
        self.objects = t.nodes("heap", "tree")
        self.grey = t.text("grey worklist", "")
        self.all: list[TracedNode] = []  # every object, in order of allocation
        self.named: dict[str, TracedNode] = {}
        self.name: list[str] = []
        self.fields: list[list[str]] = []  # each object's fields, in order of first use
        self.colour: list[int] = []
        self.roots: list[TracedNode] = []
        self.pending: list[TracedNode] = []  # the grey worklist, first in first out

    def allocate(self, name: str) -> TracedNode:
        obj = self.objects.create(0, name)
        self.all.append(obj)
        self.named[name] = obj
        self.name.append(name)
        self.fields.append([])
        self.colour.append(WHITE)
        return obj

    def link(self, holder: TracedNode, field: str, target: TracedNode | None) -> None:
        if field not in self.fields[holder.id]:
            self.fields[holder.id].append(field)
        holder.set_child(field, target)

    def shade(self, obj: TracedNode | None) -> None:
        """Turn a white object grey: it is reachable, and its fields still need scanning."""
        if obj is None or self.colour[obj.id] != WHITE:
            return
        self.colour[obj.id] = GREY
        obj.mark("frontier")
        self.pending.append(obj)
        self.grey.append(self.name[obj.id])

    def start(self) -> None:
        """Marking begins: every object a root refers to is grey, everything else white."""
        for root in self.roots:
            self.shade(root)

    def step(self, budget: int) -> int:
        """One increment of marking: scan up to `budget` grey objects. Return how many were scanned."""
        self.t.enter("collector", budget=budget)
        scanned = 0
        while scanned < budget and self.pending:
            obj = self.pending.pop(0)
            self.grey.remove(0)
            for field in self.fields[obj.id]:
                self.shade(obj.child(field))
            self.colour[obj.id] = BLACK
            obj.mark("visited")
            scanned += 1
        self.t.exit()
        return scanned

    def write(self, holder: TracedNode, field: str, target: TracedNode | None) -> None:
        """The mutator runs `holder.field = target` while marking is under way, through the write barrier."""
        self.t.enter("mutator", write=f"{self.name[holder.id]}.{field} = {'null' if target is None else self.name[target.id]}")
        if self.barrier == "insertion":
            self.shade(target)  # Dijkstra: never let a black object point to a white one
        elif self.barrier == "deletion":
            self.shade(holder.child(field))  # Yuasa: whatever was reachable when marking began stays so
        self.link(holder, field, target)
        if target is not None and self.colour[holder.id] == BLACK and self.colour[target.id] == WHITE:
            self.t.note(f"Black {self.name[holder.id]} now points to white {self.name[target.id]}, and the collector never scans a black object again")
        self.t.exit()

    def finish(self) -> list[str]:
        """Scan the remaining grey objects, then sweep: free every white object and turn black ones
        white for the next collection. Return the names of the objects freed."""
        while self.pending:
            self.step(len(self.pending))
        self.t.note("No grey objects are left, so marking is over. Sweep: free every object that is still white")
        reachable = self.reachable()
        freed = []
        for obj in self.all:
            if self.colour[obj.id] == WHITE:
                if reachable[obj.id]:
                    holder = self.holder_of(obj, reachable)
                    self.t.note(
                        f"{self.name[obj.id]} is still white, so it is freed, but {self.name[holder.id]} points to it: "
                        "the program is left holding a dangling pointer"
                    )
                obj.mark("rejected")
                self.objects.free(obj)
                freed.append(self.name[obj.id])
            else:
                self.colour[obj.id] = WHITE
                obj.mark("idle")
        return freed

    def reachable(self) -> list[bool]:
        """Which objects the program can still reach from its roots, untraced."""
        seen = [False] * len(self.all)
        pending = list(self.roots)
        while pending:
            obj = pending.pop()
            if seen[obj.id]:
                continue
            seen[obj.id] = True
            for field in self.fields[obj.id]:
                target = obj.child(field)
                if target is not None:
                    pending.append(target)
        return seen

    def holder_of(self, obj: TracedNode, reachable: list[bool]) -> TracedNode:
        """The first reachable object, in allocation order, with a field that points to `obj`."""
        for holder in self.all:
            if reachable[holder.id]:
                for field in self.fields[holder.id]:
                    if holder.child(field) is obj:
                        return holder
        return obj


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Grey")
    t.legend("visited", "Black")
    t.legend("rejected", "White: garbage")
    gc = Collector(t, input["barrier"])
    for name in input["objects"]:
        gc.allocate(name)
    for holder, field, target in input["fields"]:
        gc.link(gc.named[holder], field, gc.named[target])
    for variable, target in input["roots"]:
        gc.roots.append(gc.named[target])
        gc.objects.pointer(variable, gc.named[target])
    t.set("write barrier", input["barrier"])
    gc.start()
    for step in input["steps"]:
        if step[0] == "mark":
            gc.step(step[1])
        elif step[0] == "write":
            target = None if step[3] is None else gc.named[step[3]]
            gc.write(gc.named[step[1]], step[2], target)
    freed = gc.finish()
    t.set("freed", len(freed))
