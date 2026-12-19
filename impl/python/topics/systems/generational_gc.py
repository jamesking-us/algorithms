"""Generational garbage collection: most objects die young, so new objects go into a small nursery
that is collected often and cheaply. A minor collection traces only the young objects, starting from
the roots and from the remembered set, copies the survivors into the survivor space, and promotes an
object that survives a second time into the old generation, which a minor collection never examines.
The remembered set lists the old objects that point to young ones: the write barrier adds an old
object to it whenever the program stores a pointer to a young object into it. Without the barrier, a
young object reachable only from an old one is freed while still in use."""

from algoviz import TracedGraph, TracedGrid, Tracer

NURSERY, SURVIVOR = range(2)  # rows of the young generation table
ROOTS = 0  # the graph node that stands for the roots


class Heap:
    def __init__(self, size: int, barrier: bool, t: Tracer) -> None:
        self.t = t
        self.size = size
        self.barrier = barrier
        self.graph: TracedGraph = t.empty_graph("heap", True)
        self.graph.add_node("roots")
        self.young: TracedGrid = t.table("young generation", ["nursery", "survivor"], [str(k) for k in range(size)])
        self.old = t.symbol_list("old generation")
        self.remembered = t.symbol_queue("remembered set")
        self.names = ["roots"]  # by graph node
        self.number: dict[str, int] = {}  # by name
        self.where = ["roots"]  # "nursery", "survivor", "old" or "freed", by node
        self.refs: list[list[int]] = [[]]  # the objects each one points to, in the order the pointers were stored
        self.recorded: list[int] = []  # the old objects in the remembered set
        self.nursery: list[int] = []
        self.survivors: list[int] = []
        self.collections = 0
        self.explained: set[str] = set()

    def explain(self, key: str, text: str) -> None:
        if key not in self.explained:
            self.explained.add(key)
            self.t.note(text)

    def young_object(self, node: int) -> bool:
        return self.where[node] == "nursery" or self.where[node] == "survivor"

    def allocate(self, name: str) -> None:
        if len(self.nursery) == self.size:
            self.explain("full", f"The nursery is full: a minor collection runs before {name} can be allocated")
            self.minor()
        node = self.graph.add_node(name)
        self.names.append(name)
        self.number[name] = node
        self.where.append("nursery")
        self.refs.append([])
        self.young.set_text(NURSERY, len(self.nursery), name)
        self.nursery.append(node)
        self.graph.mark_node(node, "frontier")

    def link(self, source: int, target: int) -> None:
        """Store a pointer to `target` in `source`. The write barrier runs on every such store."""
        if target in self.refs[source]:
            return
        self.refs[source].append(target)
        self.graph.add_edge(source, target)
        if source != ROOTS and self.where[source] == "old" and self.young_object(target):
            if not self.barrier:
                self.explain("no barrier", f"{self.names[source]} is old and {self.names[target]} young, but there is "
                                           f"no write barrier: nothing records this pointer")
            elif source not in self.recorded:
                self.recorded.append(source)
                self.remembered.push(self.names[source])
                self.explain("barrier", f"{self.names[source]} is old and now points to the young "
                                        f"{self.names[target]}: the write barrier puts {self.names[source]} in the "
                                        f"remembered set")

    def unlink(self, source: int, target: int) -> None:
        if target in self.refs[source]:
            self.refs[source].remove(target)
            self.graph.remove_edge(source, target)

    def minor(self) -> None:
        """Trace the young objects from the roots and the remembered set, keep the survivors, free the rest."""
        self.collections += 1
        self.t.set("minor collections", self.collections)
        reached: list[int] = []

        def reach(node: int) -> None:
            if self.young_object(node) and node not in reached:
                reached.append(node)
                self.graph.mark_node(node, "visited")

        for target in self.graph.neighbors(ROOTS):
            reach(target)
        kept: list[int] = []  # remembered objects, scanned as if they were roots
        while not self.remembered.empty():
            node = self.number[self.remembered.pop()]
            kept.append(node)
            self.explain("scan", f"{self.names[node]} is in the remembered set: the collector follows its pointers "
                                 f"as if it were a root, without tracing the rest of the old generation")
            for target in self.graph.neighbors(node):
                reach(target)
        scanned = 0
        while scanned < len(reached):  # the reached objects are the work list
            for target in self.graph.neighbors(reached[scanned]):
                reach(target)
            scanned += 1
        promoted: list[int] = []
        survivors: list[int] = []
        for node in reached:
            if self.where[node] == "survivor":
                self.where[node] = "old"
                self.old.append(self.names[node])
                self.graph.mark_node(node, "done")
                promoted.append(node)
                self.explain("promote", f"{self.names[node]} has survived a second collection: it is promoted to "
                                        f"the old generation and no minor collection will look at it again")
            else:
                survivors.append(node)
        dead = [node for node in self.nursery + self.survivors if node not in reached]
        for node in dead:
            self.where[node] = "freed"
            self.graph.mark_node(node, "rejected")
            for target in list(self.refs[node]):
                self.unlink(node, target)
        for k in range(len(self.nursery)):
            self.young.clear(NURSERY, k)
        for k in range(len(self.survivors)):
            self.young.clear(SURVIVOR, k)
        for k, node in enumerate(survivors):
            self.where[node] = "survivor"
            self.young.set_text(SURVIVOR, k, self.names[node])
            self.graph.mark_node(node, "frontier")
        self.nursery = []
        self.survivors = survivors
        self.recorded = []
        for node in kept + promoted:  # old objects that still point into the young generation stay remembered
            if node not in self.recorded and any(self.young_object(target) for target in self.refs[node]):
                self.recorded.append(node)
                self.remembered.push(self.names[node])
        for node in range(1, len(self.names)):
            for target in self.refs[node]:
                if self.where[node] == "old" and target in dead:
                    self.graph.mark_edge(node, target, "rejected")
                    self.t.note(f"{self.names[node]} still points to {self.names[target]}, which has just been freed: "
                                f"no root or remembered object led the collector to it")
        self.t.set("last collection", f"traced {len(reached)}, freed {len(dead)}, promoted {len(promoted)}")


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Young")
    t.legend("visited", "Reached")
    t.legend("done", "Old")
    t.legend("rejected", "Freed")
    heap = Heap(input["nursery"], input["barrier"], t)
    for op in input["ops"]:
        if op[0] == "new":
            t.set("program", f"new {op[1]}")
            heap.allocate(op[1])
        elif op[0] == "minor":
            t.set("program", "collect")
            heap.minor()
        else:
            source = ROOTS if op[0] in ("root", "drop") else heap.number[op[1]]
            target = heap.number[op[-1]]
            if heap.where[source] == "freed" or heap.where[target] == "freed":
                continue  # a real program cannot name an object it cannot reach; a script can, so skip it
            t.set("program", f"{op[0]} {op[1]}" if source == ROOTS else f"{op[0]} {op[1]} -> {op[2]}")
            if op[0] in ("root", "link"):
                heap.link(source, target)
            else:
                heap.unlink(source, target)
    t.set("program", None)
    old = sum(1 for where in heap.where if where == "old")
    t.note(f"After {heap.collections} minor collections the old generation holds {old} "
           f"{'object' if old == 1 else 'objects'}")
