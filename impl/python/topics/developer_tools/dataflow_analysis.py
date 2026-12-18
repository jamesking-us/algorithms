"""Dataflow analysis (reaching definitions): for every block of a control-flow graph, work out which
assignments made earlier may still be in force when control arrives there, by passing sets along the
edges until nothing changes."""

from algoviz import TracedGraph, TracedGrid, TracedQueue, Tracer


class ReachingDefinitions:
    """Blocks of straight-line code joined by jumps, and the definitions (assignments) inside them.

    Each set of definitions is one integer with bit d set when definition d is in the set.
    gen[b] holds the definitions block b makes that are still in force at its end;
    kill[b] holds every other definition of a variable that b assigns.
    """

    def __init__(self, graph: TracedGraph, definitions: list[dict], t: Tracer) -> None:
        self.graph = graph
        self.t = t
        blocks = graph.size()
        self.count = len(definitions)
        self.name = [f"d{d + 1}" for d in range(self.count)]
        self.variable = [definition["variable"] for definition in definitions]
        self.gen = [0] * blocks
        self.kill = [0] * blocks
        for d in range(self.count):
            block = definitions[d]["block"]
            for other in range(self.count):
                if other != d and self.variable[other] == self.variable[d]:
                    if definitions[other]["block"] != block:
                        self.kill[block] |= 1 << other
                    elif other < d:
                        self.gen[block] &= ~(1 << other)  # overwritten later in the same block
            self.gen[block] |= 1 << d
        self.predecessors: list[list[int]] = [[] for _ in range(blocks)]
        for u, v, _ in graph.edges():
            self.predecessors[v].append(u)
        self.into = [0] * blocks  # IN: the definitions that may reach the start of each block
        self.out = [0] * blocks  # OUT: those that may reach its end

        rows = []
        for block in range(blocks):
            rows.append(f"IN {graph.label(block)}")
            rows.append(f"OUT {graph.label(block)}")
        columns = [f"{self.name[d]}: {definitions[d]['text']}" for d in range(self.count)]
        self.table: TracedGrid = t.table("sets", rows, columns)
        for block in range(blocks):
            for d in range(self.count):
                if self.gen[block] >> d & 1:
                    self.table.set_text(2 * block + 1, d, "gen")
                elif self.kill[block] >> d & 1:
                    self.table.set_text(2 * block + 1, d, "kill")
                    self.table.mark(2 * block + 1, d, "rejected")

    def show(self, row: int, before: int, after: int) -> None:
        """Mark the definitions that have just joined a set."""
        for d in range(self.count):
            if after >> d & 1 and not before >> d & 1:
                self.table.mark(row, d, "done")

    def analyse(self) -> int:
        """Process blocks from a worklist until no set changes. Returns how many times a block was processed.

        IN[b] is the union of OUT over b's predecessors, and OUT[b] = gen[b] | (IN[b] & ~kill[b]). When
        OUT[b] grows, every successor of b has to be looked at again.
        """
        graph, t = self.graph, self.t
        worklist: TracedQueue = t.queue("worklist", of="cfg")
        queued = [True] * graph.size()
        seen = [False] * graph.size()
        for block in range(graph.size()):
            worklist.push(block)
        processed = 0
        while not worklist.empty():
            block = worklist.pop()
            queued[block] = False
            processed += 1
            t.set("blocks processed", processed)
            if seen[block]:
                t.note(f"{graph.label(block)} again: the OUT set of a block that leads here has grown since "
                       "it was last processed")
            seen[block] = True
            graph.mark_node(block, "active")

            arriving = 0
            for predecessor in self.predecessors[block]:
                graph.inspect(predecessor, block)
                arriving |= self.out[predecessor]
            self.show(2 * block, self.into[block], arriving)
            self.into[block] = arriving

            leaving = self.gen[block] | (arriving & ~self.kill[block])
            if leaving != self.out[block]:
                self.show(2 * block + 1, self.out[block], leaving)
                self.out[block] = leaving
                for successor in graph.neighbors(block):
                    if not queued[successor]:
                        queued[successor] = True
                        worklist.push(successor)
            graph.mark_node(block, "visited")
        return processed

    def describe(self, block: int) -> str:
        """Which definitions of each variable may reach the start of a block, in words."""
        parts = []
        listed = [False] * self.count
        for d in range(self.count):
            if listed[d]:
                continue
            names = []
            for other in range(d, self.count):
                if self.variable[other] == self.variable[d]:
                    listed[other] = True
                    if self.into[block] >> other & 1:
                        names.append(self.name[other])
            if names:
                parts.append(f"{self.variable[d]} from {' or '.join(names)}")
            else:
                parts.append(f"no definition of {self.variable[d]}")
        return f"At the start of {self.graph.label(block)}: " + "; ".join(parts)


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "In the set")
    t.legend("rejected", "Killed by this block")
    graph = t.graph("cfg", input["cfg"])
    analysis = ReachingDefinitions(graph, input["definitions"], t)
    analysis.analyse()
    t.note(analysis.describe(graph.size() - 1))
