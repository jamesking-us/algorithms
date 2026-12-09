"""Reference counting: every object counts the references to it. Storing a reference adds one,
overwriting or dropping one takes one away, and an object whose count falls to 0 is freed at
once, which releases everything it refers to in turn. A cycle keeps its own counts above 0."""

from algoviz import Tracer
from algoviz.tracer import TracedNode


class Heap:
    """Objects with named fields, and the program's variables that refer to them."""

    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.objects = t.nodes("heap", "tree")
        self.live: list[TracedNode] = []  # allocated objects, in order of creation
        self.named: dict[str, TracedNode] = {}  # the same, by name
        self.name: dict[int, str] = {}  # node id -> name
        self.count: dict[int, int] = {}  # node id -> reference count
        self.fields: dict[int, list[str]] = {}  # node id -> its fields, in order of first use
        self.weak: dict[int, set[str]] = {}  # node id -> the fields that hold a weak reference
        self.variables: dict[str, TracedNode | None] = {}
        self.order: list[str] = []  # variable names in order of first use

    def allocate(self, name: str) -> TracedNode:
        """A new object. Its count is 0 until something refers to it."""
        obj = self.objects.create(0, name)
        self.live.append(obj)
        self.named[name] = obj
        self.name[obj.id] = name
        self.count[obj.id] = 0
        self.fields[obj.id] = []
        self.weak[obj.id] = set()
        return obj

    def retain(self, obj: TracedNode | None) -> None:
        if obj is None:
            return
        self.count[obj.id] += 1
        obj.note(f"rc={self.count[obj.id]}")

    def release(self, obj: TracedNode | None) -> None:
        """Take one reference away. At 0 the object is garbage: free it now."""
        if obj is None:
            return
        self.count[obj.id] -= 1
        obj.note(f"rc={self.count[obj.id]}")
        if self.count[obj.id] == 0:
            self.free(obj)

    def free(self, obj: TracedNode) -> None:
        """Release every strong reference the object holds, which may free more objects, then the object."""
        self.t.enter("free", object=self.name[obj.id])
        for field in self.fields[obj.id]:
            target = obj.child(field)
            if target is not None and field not in self.weak[obj.id]:
                obj.set_child(field, None)
                self.release(target)
        self.clear_weak_references_to(obj)
        self.objects.free(obj)
        self.live.remove(obj)
        del self.named[self.name[obj.id]]
        self.t.exit()

    def clear_weak_references_to(self, obj: TracedNode) -> None:
        """A weak reference does not keep its target alive; when the target goes, it becomes null."""
        for holder in self.live:
            for field in self.fields[holder.id]:
                if field in self.weak[holder.id] and holder.child(field) is obj:
                    holder.set_child(field, None)

    def assign(self, variable: str, obj: TracedNode | None) -> None:
        """variable = obj. Count the new reference before dropping the old one, so that x = x is safe."""
        if variable not in self.variables:
            self.order.append(variable)
        old = self.variables.get(variable)
        self.retain(obj)
        self.variables[variable] = obj
        self.objects.pointer(variable, obj)
        self.release(old)

    def store(self, holder: TracedNode, field: str, obj: TracedNode | None, weak: bool) -> None:
        """holder.field = obj. A weak reference is stored without counting it."""
        if field not in self.fields[holder.id]:
            self.fields[holder.id].append(field)
        old = holder.child(field)
        was_weak = field in self.weak[holder.id]
        if weak:
            self.weak[holder.id].add(field)
        else:
            self.weak[holder.id].discard(field)
            self.retain(obj)
        holder.set_child(field, obj)
        if not was_weak:
            self.release(old)

    def leaked(self) -> list[TracedNode]:
        """Objects still allocated that no variable can reach: a cycle keeps their counts up."""
        reached: set[int] = set()
        pending = [self.variables[v] for v in self.order if self.variables[v] is not None]
        while pending:
            obj = pending.pop()
            if obj.id in reached:
                continue
            reached.add(obj.id)
            for field in self.fields[obj.id]:
                target = obj.child(field)
                if target is not None:
                    pending.append(target)
        return [obj for obj in self.live if obj.id not in reached]

    def counts(self) -> dict[str, int]:
        """The reference count of every live object, by name. Untraced."""
        return {self.name[obj.id]: self.count[obj.id] for obj in self.live}


def execute(heap: Heap, step: list) -> None:
    """Carry out one step of the program."""
    op = step[0]
    if op == "new":  # variable = new Name
        heap.assign(step[1], heap.allocate(step[2]))
    elif op == "new_field":  # Holder.field = new Name
        heap.store(heap.named[step[1]], step[2], heap.allocate(step[3]), False)
    elif op == "copy":  # variable = other variable
        heap.assign(step[1], heap.variables.get(step[2]))
    elif op == "drop":  # variable = null
        heap.assign(step[1], None)
    elif op == "store" or op == "weak":  # Holder.field = Target or null
        target = None if step[3] is None else heap.named[step[3]]
        heap.store(heap.named[step[1]], step[2], target, op == "weak")


def run(input: dict, t: Tracer) -> None:
    t.legend("rejected", "Leaked")
    heap = Heap(t)
    for step in input["program"]:
        execute(heap, step)
    lost = heap.leaked()
    for obj in lost:
        obj.mark("rejected")
    if lost:
        names = ", ".join(heap.name[obj.id] for obj in lost)
        t.note(f"No variable reaches {names}, yet their counts are not 0: a cycle among them holds them up, so they are never freed")
    t.set("leaked", len(lost))
