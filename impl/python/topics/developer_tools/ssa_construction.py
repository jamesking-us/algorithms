"""SSA construction: find which block dominates which, place a phi function wherever two definitions of
a variable can meet, and rename so that every name is assigned exactly once."""

from algoviz import TracedGraph, Tracer


def is_variable(token: str) -> bool:
    """Variables start with a small letter. `if` and `return` are keywords, and a name that ends with
    a bracket, such as `f(`, is a function."""
    return "a" <= token[0] <= "z" and not token.endswith("(") and token not in ("if", "return")


def join(tokens: list[str]) -> str:
    """Tokens as source text: spaces between them, except inside the brackets of a call."""
    text = ""
    for k, token in enumerate(tokens):
        if k > 0 and not tokens[k - 1].endswith("(") and token not in (")", ","):
            text += " "
        text += token
    return text


class Phi:
    """A phi function at the top of a block: one argument for each predecessor of the block."""

    def __init__(self, variable: int, arguments: int) -> None:
        self.variable = variable
        self.target = ""
        self.arguments = [""] * arguments
        self.row = -1  # its row in the table of code


class SsaBuilder:
    """A control-flow graph whose block 0 is the entry, and the statements of each block.

    A statement is {"def": variable, "expr": tokens} for an assignment, or {"expr": tokens} for a
    branch or a return. A set of blocks is one integer with bit b set when block b is in it.
    """

    def __init__(self, graph: TracedGraph, blocks: list[list[dict]], t: Tracer) -> None:
        self.graph = graph
        self.blocks = blocks
        self.t = t
        self.n = graph.size()
        self.successors: list[list[int]] = [[] for _ in range(self.n)]
        self.predecessors: list[list[int]] = [[] for _ in range(self.n)]
        for u, v, _ in graph.edges():
            self.successors[u].append(v)
            self.predecessors[v].append(u)
        if self.predecessors[0]:
            raise ValueError("the entry block must have no predecessor")
        seen = [False] * self.n
        seen[0] = True
        stack = [0]
        while stack:
            u = stack.pop()
            for v in self.successors[u]:
                if not seen[v]:
                    seen[v] = True
                    stack.append(v)
        if not all(seen):
            raise ValueError("every block must be reachable from the entry")
        self.variables: list[str] = []  # in order of first appearance
        self.first_row: list[int] = []  # the row of each block's first statement in the table of code
        labels: list[str] = []
        widest = 1  # the most names one statement reads, or one phi merges
        for b in range(self.n):
            self.first_row.append(len(labels))
            widest = max(widest, len(self.predecessors[b]))
            for statement in blocks[b]:
                target = statement.get("def", "")
                tokens = statement["expr"]
                reads = [token for token in tokens if is_variable(token)]
                widest = max(widest, len(reads))
                for name in [target] + reads:
                    if name != "" and name not in self.variables:
                        self.variables.append(name)
                text = join(tokens) if target == "" else f"{target} = {join(tokens)}"
                labels.append(f"{graph.label(b)}: {text}")
        self.code = t.table("code", labels, ["defines"] + [f"arg {k + 1}" for k in range(widest)])
        self.dom = [0] * self.n
        self.idom = [-1] * self.n
        self.frontier = [0] * self.n
        self.phis: list[list[Phi]] = [[] for _ in range(self.n)]
        self.renamed: list[list[str]] = [[] for _ in range(self.n)]  # the statements of each block in SSA form
        self.counter = [0] * len(self.variables)
        self.stack = [[0] for _ in self.variables]  # version 0 is the value a variable has on entry

    def names(self, blocks: int) -> str:
        """The labels of a set of blocks."""
        return " ".join(self.graph.label(b) for b in range(self.n) if blocks >> b & 1)

    def dominators(self) -> int:
        """dom[b], the blocks that are on every path from the entry to b. Returns the number of passes.

        The entry is dominated only by itself. Every other block starts with all blocks and is cut down
        to itself plus what all its predecessors agree on, until a whole pass changes nothing.
        """
        graph, t = self.graph, self.t
        everything = (1 << self.n) - 1
        for b in range(self.n):
            self.dom[b] = 1 if b == 0 else everything
            t.set(f"dom {graph.label(b)}", self.names(self.dom[b]))
        passes = 0
        changed = True
        while changed:
            changed = False
            passes += 1
            t.set("pass", passes)
            for b in range(1, self.n):
                graph.mark_node(b, "active")
                agreed = everything
                for p in self.predecessors[b]:
                    graph.inspect(p, b)
                    agreed &= self.dom[p]
                agreed |= 1 << b
                if agreed != self.dom[b]:
                    self.dom[b] = agreed
                    t.set(f"dom {graph.label(b)}", self.names(agreed))
                    changed = True
                graph.mark_node(b, "idle")
        t.set("pass", None)
        return passes

    def immediate_dominators(self) -> None:
        """idom[b], the closest block that dominates b and is not b. These links form a tree with the
        entry at its root.

        The dominators of a block lie on one chain from the entry, so the closest is the one with the
        most dominators of its own.
        """
        for b in range(1, self.n):
            best = -1
            for d in range(self.n):
                if d != b and self.dom[b] >> d & 1:
                    if best == -1 or bin(self.dom[d]).count("1") > bin(self.dom[best]).count("1"):
                        best = d
            self.idom[b] = best
        for b in range(self.n):
            self.t.set(f"dom {self.graph.label(b)}", None)
        for b in range(1, self.n):
            self.t.set(f"idom {self.graph.label(b)}", self.graph.label(self.idom[b]))

    def frontiers(self) -> None:
        """frontier[b]: the blocks where b's dominance ends. Such a block has a predecessor that b
        dominates, but b does not strictly dominate the block itself.

        For each block with several predecessors, climb the idom links from each predecessor and
        stop at the block's own immediate dominator: every block passed has it in its frontier.
        """
        for b in range(self.n):
            if len(self.predecessors[b]) < 2:
                continue
            for p in self.predecessors[b]:
                self.graph.inspect(p, b)
                runner = p
                while runner != self.idom[b]:
                    if not self.frontier[runner] >> b & 1:
                        self.frontier[runner] |= 1 << b
                        self.t.set(f"DF {self.graph.label(runner)}", self.names(self.frontier[runner]))
                    runner = self.idom[runner]

    def place_phis(self) -> int:
        """Give a variable a phi at every block in the dominance frontier of a block that assigns it.
        The phi is itself an assignment, so its block's frontier counts too. Returns the number placed."""
        graph, t = self.graph, self.t
        placed = 0
        for v in range(len(self.variables)):
            name = self.variables[v]
            work = [b for b in range(self.n) if any(s.get("def", "") == name for s in self.blocks[b])]
            if not work:
                continue
            t.set("variable", name)
            queued = [False] * self.n
            for b in work:
                queued[b] = True
                graph.mark_node(b, "done")
            has_phi = [False] * self.n
            found = 0
            while work:
                b = work.pop(0)
                for d in range(self.n):
                    if self.frontier[b] >> d & 1 and not has_phi[d]:
                        has_phi[d] = True
                        phi = Phi(v, len(self.predecessors[d]))
                        self.phis[d].append(phi)
                        found += 1
                        graph.mark_node(d, "target")
                        phi.row = self.code.add_row(f"{graph.label(d)}: {name} = phi")
                        self.code.mark(phi.row, 0, "target")
                        t.note(f"Phi for {name} at {graph.label(d)}: it is in the dominance frontier of "
                               f"{graph.label(b)}, which assigns {name}")
                        if not queued[d]:
                            queued[d] = True
                            work.append(d)
            if found == 0:
                t.note(f"No phi for {name}: the blocks that assign it have empty dominance frontiers")
            for b in range(self.n):
                if queued[b]:
                    graph.mark_node(b, "idle")
            placed += found
        t.set("variable", None)
        return placed

    def current(self, v: int) -> str:
        """The name that variable v goes by at this point of the walk."""
        return f"{self.variables[v]}{self.stack[v][-1]}"

    def fresh(self, v: int) -> str:
        """A new name for variable v, which is from now on the current one."""
        self.counter[v] += 1
        self.stack[v].append(self.counter[v])
        return self.current(v)

    def rename(self, b: int) -> None:
        """Rename block b, tell the phis of its successors which name arrives from b, rename the blocks
        b immediately dominates, and then forget the names b introduced. Called on the entry, this
        walks the whole dominator tree."""
        graph = self.graph
        graph.mark_node(b, "active")
        pushed: list[int] = []
        for phi in self.phis[b]:
            phi.target = self.fresh(phi.variable)
            pushed.append(phi.variable)
            self.code.set_text(phi.row, 0, phi.target)
        for k in range(len(self.blocks[b])):
            statement = self.blocks[b][k]
            row = self.first_row[b] + k
            tokens: list[str] = []
            reads = 0
            for token in statement["expr"]:
                if is_variable(token):
                    token = self.current(self.variables.index(token))
                    reads += 1
                    self.code.set_text(row, reads, token)
                tokens.append(token)
            text = join(tokens)
            if statement.get("def", "") != "":
                v = self.variables.index(statement["def"])
                name = self.fresh(v)
                pushed.append(v)
                self.code.set_text(row, 0, name)
                text = f"{name} = {text}"
            self.renamed[b].append(text)
            self.t.set("in SSA form", text)
        for s in self.successors[b]:
            position = self.predecessors[s].index(b)
            if self.phis[s]:
                graph.inspect(b, s)
            for phi in self.phis[s]:
                phi.arguments[position] = self.current(phi.variable)
                self.code.set_text(phi.row, 1 + position, phi.arguments[position])
        for child in range(1, self.n):
            if self.idom[child] == b:
                self.rename(child)
        for v in reversed(pushed):
            self.stack[v].pop()
        graph.mark_node(b, "visited")

    def build(self) -> int:
        """Run every step. Returns the number of phi functions placed."""
        self.dominators()
        self.immediate_dominators()
        self.frontiers()
        placed = self.place_phis()
        self.rename(0)
        self.t.set("in SSA form", None)
        return placed


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Assigns the variable")
    t.legend("target", "Gets a phi")
    t.legend("visited", "Renamed")
    t.legend("active", "Being renamed")
    graph = t.graph("cfg", input["cfg"])
    builder = SsaBuilder(graph, input["blocks"], t)
    placed = builder.build()
    if placed == 0:
        t.note("No two definitions of a variable ever meet, so no phi was needed: every name is assigned once")
    else:
        t.note(f"{placed} phi function{'' if placed == 1 else 's'} placed: every name is now assigned exactly once")
