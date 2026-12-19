"""Register allocation: work out where each temporary of a piece of straight-line code is live, then
fit the temporaries into k registers twice, by linear scan over live intervals and by colouring the
interference graph."""

from algoviz import TracedGraph, Tracer

REGISTER_STATES = ["path", "tree", "pivot"]  # the mark that stands for each register


def is_variable(token: str) -> bool:
    """Temporaries start with a small letter. `return` is a keyword, and a name that ends with a
    bracket, such as `f(`, is a function."""
    return "a" <= token[0] <= "z" and not token.endswith("(") and token != "return"


def join(tokens: list[str]) -> str:
    """Tokens as source text: spaces between them, except inside the brackets of a call."""
    text = ""
    for k, token in enumerate(tokens):
        if k > 0 and not tokens[k - 1].endswith("(") and token not in (")", ","):
            text += " "
        text += token
    return text


class Allocator:
    """Straight-line code over temporaries, and k registers to keep them in.

    A statement is {"def": temporary, "expr": tokens} or, for one that assigns nothing, {"expr": tokens}.
    Every temporary is written before it is read. `register[v]` is the register a temporary ends up
    in, or -1 if it is spilled to memory.
    """

    def __init__(self, code: list[dict], registers: int, t: Tracer) -> None:
        if registers < 1 or registers > len(REGISTER_STATES):
            raise ValueError(f"the number of registers must be from 1 to {len(REGISTER_STATES)}")
        self.t = t
        self.k = registers
        self.names: list[str] = []
        self.target: list[int] = []  # the temporary each statement assigns, or -1
        self.uses: list[list[int]] = []  # the temporaries each statement reads
        labels: list[str] = []
        for number, statement in enumerate(code):
            reads: list[int] = []
            for token in statement["expr"]:
                if is_variable(token):
                    if token not in self.names:
                        raise ValueError(f"{token} is read before it is written")
                    if self.names.index(token) not in reads:
                        reads.append(self.names.index(token))
            self.uses.append(reads)
            name = statement.get("def", "")
            if name != "" and name not in self.names:
                self.names.append(name)
            self.target.append(self.names.index(name) if name != "" else -1)
            text = join(statement["expr"])
            labels.append(f"{number + 1}: {text}" if name == "" else f"{number + 1}: {name} = {text}")
        self.lines = len(code)
        self.count = len(self.names)
        self.live_out = [0] * self.lines  # bit v is set when temporary v is needed after the statement
        self.start = [-1] * self.count  # first and last statement that mentions each temporary
        self.end = [-1] * self.count
        self.live = t.table("live", labels, self.names)
        self.result = t.table("registers", ["linear scan", "colouring"], self.names)

    def liveness(self) -> None:
        """Walk the code backwards. A temporary is live after a statement if a later statement reads
        it before any statement writes it again."""
        live = 0
        for line in range(self.lines - 1, -1, -1):
            self.live_out[line] = live
            for v in range(self.count):
                if live >> v & 1:
                    self.live.mark(line, v, "done")
            if self.target[line] != -1:
                live &= ~(1 << self.target[line])
                self.live.set_text(line, self.target[line], "def")
            for v in self.uses[line]:
                live |= 1 << v
                self.live.set_text(line, v, "both" if v == self.target[line] else "use")

    def intervals(self) -> int:
        """Each temporary's interval: from the first statement that mentions it to the last. Linear
        scan keeps no more than this, so it cannot see a gap in which the value is not needed.
        Returns the number of cells that lie in such a gap."""
        for line in range(self.lines):
            for v in self.uses[line] + [self.target[line]]:
                if v != -1:
                    if self.start[v] == -1:
                        self.start[v] = line
                    self.end[v] = line
        holes = 0
        for v in range(self.count):
            for line in range(self.start[v], self.end[v]):
                if not self.live_out[line] >> v & 1:
                    self.live.mark(line, v, "visited")
                    holes += 1
        return holes

    def show(self, row: int, v: int, register: int) -> None:
        """Write where a temporary lives into the table of results."""
        if register == -1:
            self.result.set_text(row, v, "mem")
            self.result.mark(row, v, "target")
        else:
            self.result.set_text(row, v, f"r{register + 1}")
            self.result.mark(row, v, REGISTER_STATES[register])

    def linear_scan(self) -> list[int]:
        """Take the intervals in order of their start. `active` holds the intervals that occupy a
        register now, in order of their end. An interval that starts when every register is taken
        forces a spill: of itself or of the active interval that ends last, whichever ends later."""
        order = sorted(range(self.count), key=lambda v: (self.start[v], v))
        register = [-1] * self.count
        free = [True] * self.k
        active: list[int] = []
        for v in order:
            while active and self.end[active[0]] <= self.start[v]:
                free[register[active.pop(0)]] = True  # its last use is here or earlier: the register is free
            if len(active) == self.k:
                last = active[-1]
                if self.end[last] > self.end[v]:
                    self.t.note(f"No register is free for {self.names[v]}: {self.names[last]} is needed for "
                                f"longer, so it is spilled and {self.names[v]} takes its register")
                    register[v] = register[last]
                    register[last] = -1
                    self.show(0, last, -1)
                    active.pop()
                else:
                    self.t.note(f"No register is free for {self.names[v]}, and no active interval ends "
                                f"later than it does: {self.names[v]} is spilled")
            else:
                register[v] = free.index(True)
            if register[v] != -1:
                free[register[v]] = False
                place = 0
                while place < len(active) and self.end[active[place]] <= self.end[v]:
                    place += 1
                active.insert(place, v)
            self.show(0, v, register[v])
            self.t.set("active", " ".join(self.names[u] for u in active))
        self.t.set("active", None)
        return register

    def interference(self) -> dict:
        """The interference graph: two temporaries are joined when one is assigned while the other is
        live, so they cannot share a register."""
        edges: list[list[int]] = []
        for line in range(self.lines):
            d = self.target[line]
            for v in range(self.count):
                if d != -1 and v != d and self.live_out[line] >> v & 1:
                    edge = [min(d, v), max(d, v)]
                    if edge not in edges:
                        edges.append(edge)
        return {"directed": False, "nodes": [{"label": name} for name in self.names], "edges": edges}

    def colour(self, graph: TracedGraph) -> list[int]:
        """Simplify: keep removing a temporary with fewer than k neighbours left, since whatever its
        neighbours get, a register will remain for it. If none is left, remove the one with the most
        neighbours and hope. Select: put them back in reverse order, each in the lowest register that
        none of its neighbours has; one that finds none is spilled."""
        t = self.t
        neighbours: list[list[int]] = [[] for _ in range(self.count)]
        for u, v, _ in graph.edges():
            neighbours[u].append(v)
            neighbours[v].append(u)
        degree = [len(neighbours[v]) for v in range(self.count)]
        for v in range(self.count):
            graph.set_value(v, degree[v])
        removed = [False] * self.count
        stack = t.stack("stack", of="interference")
        for _ in range(self.count):
            pick = -1
            for v in range(self.count):
                if not removed[v] and degree[v] < self.k:
                    pick = v
                    break
            if pick == -1:
                for v in range(self.count):
                    if not removed[v] and (pick == -1 or degree[v] > degree[pick]):
                        pick = v
                graph.mark_node(pick, "frontier")
                t.note(f"Every temporary left has as many neighbours as there are registers, or more: "
                       f"{self.names[pick]} has the most, so it is removed in the hope that a register is left for it")
            removed[pick] = True
            stack.push(pick)
            graph.mark_node(pick, "rejected")
            for u in neighbours[pick]:
                if not removed[u]:
                    degree[u] -= 1
                    graph.set_value(u, degree[u])
        register = [-1] * self.count
        while not stack.empty():
            v = stack.pop()
            taken = [False] * self.k
            for u in graph.neighbors(v):
                if not removed[u] and register[u] != -1:
                    taken[register[u]] = True
            removed[v] = False
            if False in taken:
                register[v] = taken.index(False)
                graph.mark_node(v, REGISTER_STATES[register[v]])
            else:
                graph.mark_node(v, "target")
                t.note(f"No register is left for {self.names[v]}: its neighbours hold every one, so it is spilled")
            self.show(1, v, register[v])
        return register


def run(input: dict, t: Tracer) -> None:
    k = input["registers"]
    t.legend("done", "Live after this line")
    t.legend("visited", "In the interval, not live")
    t.legend("rejected", "Removed from the graph")
    t.legend("frontier", "May have to be spilled")
    t.legend("target", "Spilled to memory")
    for r in range(min(k, len(REGISTER_STATES))):
        t.legend(REGISTER_STATES[r], f"In register r{r + 1}")
    t.set("registers", k)
    allocator = Allocator(input["code"], k, t)
    allocator.liveness()
    holes = allocator.intervals()
    if holes > 0:
        t.note("Some intervals have gaps in which the value is not needed. Linear scan keeps the register "
               "through the gap; the interference graph does not join temporaries across it")
    scan = allocator.linear_scan()
    graph = t.graph("interference", allocator.interference())
    coloured = allocator.colour(graph)
    t.set("spilled by linear scan", scan.count(-1))
    t.set("spilled by colouring", coloured.count(-1))
