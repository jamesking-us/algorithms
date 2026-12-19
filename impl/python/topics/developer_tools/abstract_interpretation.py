"""Abstract interpretation with intervals: run a program on ranges of values instead of values, joining
ranges where paths meet and widening at loop headers so that the run ends, then narrow once, and use
the ranges to prove that an array index stays in bounds."""

from algoviz import TracedGraph, Tracer

INF = 1_000_000_000  # a bound this large stands for infinity


def bound(value: int) -> str:
    """A bound as text."""
    if value >= INF:
        return "∞"
    if value <= -INF:
        return "-∞"
    return str(value)


def interval(lo: int, hi: int) -> str:
    return f"[{bound(lo)}, {bound(hi)}]"


def clamp(value: int) -> int:
    return max(-INF, min(INF, value))


def join(a: list[int], b: list[int]) -> list[int]:
    """The smallest state that covers both. A state holds lo and hi for each variable in turn."""
    out = []
    for k in range(0, len(a), 2):
        out.append(min(a[k], b[k]))
        out.append(max(a[k + 1], b[k + 1]))
    return out


def widen(old: list[int], new: list[int]) -> list[int]:
    """A bound that has moved since last time is not followed step by step: it jumps to infinity."""
    out = []
    for k in range(0, len(old), 2):
        out.append(old[k] if new[k] >= old[k] else -INF)
        out.append(old[k + 1] if new[k + 1] <= old[k + 1] else INF)
    return out


def narrow(old: list[int], new: list[int]) -> list[int]:
    """Take back what widening gave away: an infinite bound is replaced by the recomputed one."""
    out = []
    for k in range(0, len(old), 2):
        out.append(new[k] if old[k] == -INF else old[k])
        out.append(new[k + 1] if old[k + 1] == INF else old[k + 1])
    return out


class IntervalAnalysis:
    """A control-flow graph whose block 0 is the entry, the statements of each block and a guard on
    each edge.

    A statement is {"def": variable, "expr": tokens}, where the tokens are one operand or
    `operand + operand` or `operand - operand`, or {"index": variable} for an access a[variable] to
    an array of `length` elements. A guard is [variable, comparison, constant] or [] for an edge that
    is always taken. `into[b]` is the state on entry to block b, or None while no path is known to
    reach it.
    """

    def __init__(self, graph: TracedGraph, input: dict, t: Tracer) -> None:
        self.graph = graph
        self.t = t
        self.n = graph.size()
        self.blocks: list[list[dict]] = input["blocks"]
        self.guards: list[list] = input["guards"]
        self.length: int = input["length"]
        self.widening: bool = input["widening"]
        self.max_visits: int = input["max_visits"]
        self.edges = [(u, v) for u, v, _ in graph.edges()]
        self.variables: list[str] = []
        for block in self.blocks:
            for statement in block:
                name = statement["def"] if "def" in statement else statement["index"]
                tokens = statement.get("expr", [])
                for token in [name] + [token for token in tokens if "a" <= token[0] <= "z"]:
                    if token not in self.variables:
                        self.variables.append(token)
        for guard in self.guards:
            if guard and guard[0] not in self.variables:
                self.variables.append(guard[0])
        self.widen_at = [False] * self.n  # the blocks an edge leads back to: every loop passes through one
        for k in range(len(self.edges)):
            u, v = self.edges[k]
            if u >= v:
                self.widen_at[v] = True
            if self.guards[k]:
                graph.label_edge(u, v, f"{self.guards[k][0]} {self.guards[k][1]} {self.guards[k][2]}")
        self.entry_row: list[int] = []
        labels: list[str] = []
        for b in range(self.n):
            self.entry_row.append(len(labels))
            labels.append(f"{graph.label(b)} entry")
            for statement in self.blocks[b]:
                if "def" in statement:
                    labels.append(f"{statement['def']} = {' '.join(statement['expr'])}")
                else:
                    labels.append(f"a[{statement['index']}] = 0")
        columns: list[str] = []
        for name in self.variables:
            columns.append(f"{name} min")
            columns.append(f"{name} max")
        self.table = t.table("ranges", labels, columns)
        self.shown: list[list[int | None]] = [[None] * len(columns) for _ in labels]
        self.into: list[list[int] | None] = [None] * self.n
        self.visits = 0

    def show(self, row: int, v: int, state: list[int]) -> None:
        """Write the range of variable v into a row of the table, if it is not there already."""
        for c in (2 * v, 2 * v + 1):
            if self.shown[row][c] != state[c]:
                self.shown[row][c] = state[c]
                if -INF < state[c] < INF:
                    self.table.set(row, c, state[c])
                else:
                    self.table.set_text(row, c, bound(state[c]))

    def show_entry(self, b: int) -> None:
        for v in range(len(self.variables)):
            self.show(self.entry_row[b], v, self.into[b])

    def operand(self, token: str, state: list[int]) -> tuple[int, int]:
        """The range of a variable, or the single value of a constant."""
        if token in self.variables:
            v = self.variables.index(token)
            return state[2 * v], state[2 * v + 1]
        return int(token), int(token)

    def evaluate(self, tokens: list[str], state: list[int]) -> tuple[int, int]:
        """The range of `operand`, `operand + operand` or `operand - operand`."""
        lo, hi = self.operand(tokens[0], state)
        if len(tokens) == 1:
            return lo, hi
        other_lo, other_hi = self.operand(tokens[2], state)
        if tokens[1] == "-":
            other_lo, other_hi = -other_hi, -other_lo
        elif tokens[1] != "+":
            raise ValueError(f"unknown operator {tokens[1]}")
        lo = -INF if lo == -INF or other_lo == -INF else clamp(lo + other_lo)
        hi = INF if hi == INF or other_hi == INF else clamp(hi + other_hi)
        return lo, hi

    def transfer(self, b: int, state: list[int], visible: bool) -> list[int]:
        """The state at the end of block b, given the state at its start."""
        state = list(state)
        for k in range(len(self.blocks[b])):
            statement = self.blocks[b][k]
            if "def" in statement:
                v = self.variables.index(statement["def"])
                state[2 * v], state[2 * v + 1] = self.evaluate(statement["expr"], state)
            else:
                v = self.variables.index(statement["index"])
            if visible:
                self.show(self.entry_row[b] + 1 + k, v, state)
        return state

    def refine(self, state: list[int], guard: list) -> list[int] | None:
        """The part of a state in which a guard holds, or None if it holds nowhere in it."""
        if not guard:
            return state
        v = self.variables.index(guard[0])
        lo, hi = state[2 * v], state[2 * v + 1]
        if guard[1] == "<":
            hi = min(hi, guard[2] - 1)
        elif guard[1] == "<=":
            hi = min(hi, guard[2])
        elif guard[1] == ">":
            lo = max(lo, guard[2] + 1)
        elif guard[1] == ">=":
            lo = max(lo, guard[2])
        else:
            raise ValueError(f"unknown comparison {guard[1]}")
        if lo > hi:
            return None
        out = list(state)
        out[2 * v], out[2 * v + 1] = lo, hi
        return out

    def analyse(self) -> bool:
        """Push states along the edges until none changes. Returns False if that took more than
        `max_visits` block visits, in which case the states are not yet safe to use."""
        graph, t = self.graph, self.t
        top = [-INF, INF] * len(self.variables)  # nothing is known about any variable on entry
        self.into[0] = top
        self.show_entry(0)
        worklist = t.queue("worklist", of="cfg")
        queued = [False] * self.n
        worklist.push(0)
        queued[0] = True
        while not worklist.empty():
            if self.visits == self.max_visits:
                return False
            b = worklist.pop()
            queued[b] = False
            self.visits += 1
            t.set("block visits", self.visits)
            graph.mark_node(b, "active")
            out = self.transfer(b, self.into[b], True)
            for k in range(len(self.edges)):
                if self.edges[k][0] != b:
                    continue
                s = self.edges[k][1]
                arriving = self.refine(out, self.guards[k])
                if arriving is None:
                    continue  # the guard cannot hold: nothing flows along this edge
                merged = arriving if self.into[s] is None else join(self.into[s], arriving)
                if self.widening and self.widen_at[s] and self.into[s] is not None:
                    widened = widen(self.into[s], merged)
                    if widened != merged:
                        t.note(f"{self.describe(self.into[s], merged)} at the loop header {graph.label(s)}: "
                               "widening sends the moving bound to infinity instead of following it")
                    merged = widened
                if merged != self.into[s]:
                    self.into[s] = merged
                    self.show_entry(s)
                    if not queued[s]:
                        queued[s] = True
                        worklist.push(s)
            graph.mark_node(b, "visited")
        return True

    def describe(self, old: list[int], new: list[int]) -> str:
        """The first variable whose range differs between two states, in words."""
        for v in range(len(self.variables)):
            if old[2 * v] != new[2 * v] or old[2 * v + 1] != new[2 * v + 1]:
                return (f"{self.variables[v]} grew from {interval(old[2 * v], old[2 * v + 1])} to "
                        f"{interval(new[2 * v], new[2 * v + 1])}")
        return "nothing changed"

    def narrowing_pass(self) -> int:
        """Recompute the entry state of every block once from its predecessors, in block order, and
        let the result replace infinite bounds. Returns how many blocks improved."""
        improved = 0
        for b in range(1, self.n):
            if self.into[b] is None:
                continue
            recomputed = None
            for k in range(len(self.edges)):
                p, s = self.edges[k]
                if s == b and self.into[p] is not None:
                    arriving = self.refine(self.transfer(p, self.into[p], False), self.guards[k])
                    if arriving is not None:
                        recomputed = arriving if recomputed is None else join(recomputed, arriving)
            if recomputed is None:
                continue
            narrowed = narrow(self.into[b], recomputed)
            if narrowed != self.into[b]:
                improved += 1
                self.graph.mark_node(b, "active")
                self.into[b] = narrowed
                self.show_entry(b)
                self.graph.mark_node(b, "visited")
        for b in range(self.n):
            if self.into[b] is not None:
                self.transfer(b, self.into[b], True)
        return improved

    def check(self) -> list[str]:
        """Decide every array access: "safe" if the whole range of the index is inside the array,
        "alarm" if some of it is outside, "unreached" if no path gets to the access."""
        verdicts: list[str] = []
        for b in range(self.n):
            state = None if self.into[b] is None else list(self.into[b])
            for k in range(len(self.blocks[b])):
                statement = self.blocks[b][k]
                row = self.entry_row[b] + 1 + k
                if state is None:
                    if "index" in statement:
                        verdicts.append("unreached")
                    continue
                if "def" in statement:
                    v = self.variables.index(statement["def"])
                    state[2 * v], state[2 * v + 1] = self.evaluate(statement["expr"], state)
                    continue
                v = self.variables.index(statement["index"])
                safe = state[2 * v] >= 0 and state[2 * v + 1] <= self.length - 1
                verdicts.append("safe" if safe else "alarm")
                self.table.mark(row, 2 * v, "done" if safe else "target")
                self.table.mark(row, 2 * v + 1, "done" if safe else "target")
                if not safe:
                    self.t.note(f"a[{statement['index']}] in {self.graph.label(b)}: {statement['index']} may be "
                                f"anywhere in {interval(state[2 * v], state[2 * v + 1])}, and the array has "
                                f"elements 0 to {self.length - 1}")
        return verdicts


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Index proved in bounds")
    t.legend("target", "Index may be out of bounds")
    t.set("array length", input["length"])
    graph = t.graph("cfg", input["cfg"])
    analysis = IntervalAnalysis(graph, input, t)
    if not analysis.analyse():
        t.note(f"Gave up after {analysis.visits} block visits with the ranges still growing: nothing is proved. "
               "Without widening the analysis needs as many rounds as the loop itself")
        return
    if not analysis.widening:
        verdicts = analysis.check()
        t.note(f"The ranges stopped changing after {analysis.visits} block visits, with no widening and so "
               f"nothing to narrow. Accesses proved in bounds: {verdicts.count('safe')} of {len(verdicts)}")
        return
    first = analysis.check()
    if "alarm" in first:
        t.note("Widening may have thrown away more than it had to: one narrowing pass, then the check again")
    else:
        t.note("Every access is proved already. One narrowing pass tightens the infinite bounds all the same")
    analysis.narrowing_pass()
    verdicts = analysis.check()
    t.note(f"After {analysis.visits} block visits and one narrowing pass: {verdicts.count('safe')} of "
           f"{len(verdicts)} accesses proved in bounds, {verdicts.count('alarm')} reported")
