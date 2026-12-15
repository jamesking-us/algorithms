"""Constrained decoding: before every choice, a state machine for the wanted format masks the tokens that would break it, so the output always parses."""

from algoviz import TracedGraph, TracedGrid, Tracer
from algoviz.tracer import TracedSymbolStack

END = "<end>"  # the token that stops decoding


def fits(kind: str, token: str) -> bool:
    """Does the token belong to the kind an arrow asks for? A kind is "string", "number" or one exact token."""
    if kind == "string":
        return token[0] == '"'
    if kind == "number":
        return token[0] == "-" or "0" <= token[0] <= "9"
    return token == kind


class Machine:
    """A finite automaton for one output format. Each arrow accepts one kind of token; state 0 is the start."""

    def __init__(self, graph: TracedGraph, kinds: list[str], accept: int) -> None:
        self.graph = graph
        self.accept = accept
        self.arrows: list[list[tuple[int, str]]] = [[] for _ in range(graph.size())]  # (target, kind) by state
        edges = graph.edges()
        for e in range(len(edges)):
            u, v, _ = edges[e]
            self.arrows[u].append((v, kinds[e]))
            graph.label_edge(u, v, kinds[e])

    def step(self, state: int, token: str) -> int:
        """The state reached by reading `token` in `state`, or -1 if no arrow accepts it."""
        for target, kind in self.arrows[state]:
            if fits(kind, token):
                return target
        return -1


def highest(scores: TracedGrid, step: int, allowed: list[bool]) -> int:
    """The allowed token with the highest score in this step's row; the earliest of several equal. -1 if none."""
    best = -1
    for c in range(scores.cols()):
        if allowed[c] and (best < 0 or scores.real_value(step, c) > scores.real_value(step, best)):
            best = c
    return best


def decode_freely(scores: TracedGrid, tokens: list[str], output: TracedSymbolStack) -> list[str]:
    """Take the top-scoring token at every step, whatever it is, until END or the last step."""
    chosen: list[str] = []
    everything = [True] * len(tokens)
    for step in range(scores.rows()):
        best = highest(scores, step, everything)
        scores.mark(step, best, "pivot")
        output.push(tokens[best])
        if tokens[best] == END:
            break
        chosen.append(tokens[best])
    return chosen


def parses(machine: Machine, text: list[str], t: Tracer) -> bool:
    """Run the machine over finished text: it parses if every token has an arrow and the walk ends in the accepting state."""
    graph = machine.graph
    state = 0
    for i in range(len(text) + 1):
        token = text[i] if i < len(text) else END
        target = machine.step(state, token)
        if target < 0:
            graph.mark_node(state, "rejected")
            if i < len(text):
                t.note(f"Token {i + 1} is {token}, which no arrow out of state {graph.label(state)} accepts: the text does not parse")
            else:
                t.note(f"The text stops in state {graph.label(state)}, before the format is complete: it does not parse")
            return False
        graph.mark_node(state, "visited")
        state = target
    if state != machine.accept:
        graph.mark_node(state, "rejected")
        t.note(f"The text stops in state {graph.label(state)}, before the format is complete: it does not parse")
        return False
    graph.mark_node(state, "done")
    return True


def decode_constrained(
    scores: TracedGrid, tokens: list[str], machine: Machine, output: TracedSymbolStack, t: Tracer,
) -> list[str] | None:
    """At every step mask the tokens the machine has no arrow for, then take the top-scoring token that is left.

    Returns the text, or None if the steps ran out before the accepting state was reached.
    """
    graph = machine.graph
    chosen: list[str] = []
    state = 0
    graph.mark_node(state, "active")
    for step in range(scores.rows()):
        allowed = [machine.step(state, token) >= 0 for token in tokens]
        for c in range(len(tokens)):
            if not allowed[c]:
                scores.mark(step, c, "rejected")
        best = highest(scores, step, allowed)
        if best < 0:
            t.note(f"No token in the vocabulary fits state {graph.label(state)}: decoding is stuck")
            return None
        scores.mark(step, best, "path")
        output.push(tokens[best])
        target = machine.step(state, tokens[best])
        graph.mark_edge(state, target, "path")
        if target != state:
            graph.mark_node(state, "visited")
        if tokens[best] != END:
            chosen.append(tokens[best])
        state = target
        if state == machine.accept:
            graph.mark_node(state, "done")
            return chosen
        graph.mark_node(state, "active")
    t.note(f"The steps ran out in state {graph.label(state)}: a mask cannot finish a text that is cut short")
    return None


def run(input: dict, t: Tracer) -> None:
    t.legend("pivot", "Unconstrained choice")
    t.legend("rejected", "Not allowed here")
    t.legend("path", "Constrained choice")
    t.legend("active", "Current state")
    t.legend("visited", "State passed")
    t.legend("done", "Accepted")
    scores = t.grid("scores", input["scores"])
    tokens = input["scores"]["col_labels"]
    machine = Machine(t.graph("machine", input["machine"]), input["kinds"], input["accept"])

    text = decode_freely(scores, tokens, t.symbol_stack("unconstrained output"))
    if parses(machine, text, t):
        t.note("The unconstrained text " + "".join(text) + " happens to parse: nothing guaranteed it")

    masked = decode_constrained(scores, tokens, machine, t.symbol_stack("constrained output"), t)
    if masked is not None:
        t.note("The constrained text " + "".join(masked) + " parses: every token followed an arrow of the machine")
