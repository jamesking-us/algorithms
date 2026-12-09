"""Subset construction: turn an NFA into a DFA whose states are the sets of states the NFA can be in."""

from algoviz import TracedNode, Tracer


def set_name(states: list[int]) -> str:
    return "{" + ",".join(str(s) for s in states) + "}"


def state_name(k: int) -> str:
    """A, B, C, ... for the DFA's states, in the order they are found."""
    return chr(ord("A") + k) if k < 26 else f"S{k}"


class SubsetConstruction:
    """The NFA is a graph whose edges carry letters, or nothing (ε). The DFA is built as linked nodes.

    Every DFA state stands for a set of NFA states, closed under ε-transitions. Its transition
    on a letter leads to the set the NFA can reach by reading that letter from any of them.
    """

    def __init__(self, input: dict, t: Tracer) -> None:
        self.t = t
        n = len(input["nodes"])
        self.start = input["start"]
        self.accepting = [False] * n
        for s in input["accept"]:
            self.accepting[s] = True
        # The arrows out of each state, in input order: (target, letters); no letters means ε.
        self.arrows: list[list[tuple[int, str]]] = [[] for _ in range(n)]
        loops = [""] * n
        for u, v, letters in input["edges"]:
            self.arrows[u].append((v, letters))
            if u == v:
                loops[u] += letters if letters else "ε"
        self.alphabet = sorted({letter for _, _, letters in input["edges"] for letter in letters})

        # The drawing cannot show an arrow from a state to itself, so a loop's letters go in the label.
        nodes = []
        for s in range(n):
            label = str(s) + (" ↺" + loops[s] if loops[s] else "")
            nodes.append({"label": label, "x": input["nodes"][s][0], "y": input["nodes"][s][1]})
        edges = [[u, v] for u, v, _ in input["edges"] if u != v]
        self.nfa = t.graph("nfa", {"directed": True, "nodes": nodes, "edges": edges})
        for u, v, letters in input["edges"]:
            if u != v:
                self.nfa.label_edge(u, v, ",".join(letters) if letters else "ε")
        for s in range(n):
            if self.accepting[s]:
                self.nfa.mark_node(s, "target")

        self.dfa = t.nodes("dfa", "tree")
        self.sets: list[list[int]] = []  # the NFA states of each DFA state
        self.found: dict[str, int] = {}  # a set's name to its DFA state
        self.states: list[TracedNode] = []
        self.loops: list[str] = []  # the letters on which each DFA state stays where it is

    def rest(self, s: int) -> str:
        """How an NFA state is drawn when it is not in play: accepting states stay marked."""
        return "target" if self.accepting[s] else "idle"

    def move(self, states: list[int], letter: str) -> list[int]:
        """The NFA states one arrow labelled `letter` away from any of `states`."""
        reached: list[int] = []
        for s in states:
            for v, letters in self.arrows[s]:
                if letter in letters:
                    self.nfa.inspect(s, v)
                    if v not in reached:
                        reached.append(v)
                        self.nfa.mark_node(v, "frontier")
        return reached

    def closure(self, states: list[int]) -> list[int]:
        """`states` and every NFA state reachable from them along ε-arrows alone, in increasing order."""
        inside = [False] * len(self.arrows)
        for s in states:
            inside[s] = True
        stack = list(states)
        while stack:
            s = stack.pop()
            for v, letters in self.arrows[s]:
                if letters == "":
                    self.nfa.inspect(s, v)
                    if not inside[v]:
                        inside[v] = True
                        self.nfa.mark_node(v, "frontier")
                        stack.append(v)
        return [s for s in range(len(inside)) if inside[s]]

    def state_for(self, states: list[int]) -> int:
        """The DFA state for a set of NFA states, made if the set has not been seen before."""
        name = set_name(states)
        if name in self.found:
            return self.found[name]
        k = len(self.sets)
        self.sets.append(states)
        self.found[name] = k
        self.states.append(self.dfa.create(k, state_name(k)))
        self.loops.append("")
        self.t.set(state_name(k), name)
        self.states[k].mark("frontier")
        return k

    def build(self) -> None:
        self.nfa.mark_node(self.start, "frontier")
        self.state_for(self.closure([self.start]))
        for s in self.sets[0]:
            self.nfa.mark_node(s, self.rest(s))
        k = 0
        while k < len(self.sets):  # the states not yet processed are those from k on, in the order found
            current = self.sets[k]
            self.states[k].mark("active")
            for s in current:
                self.nfa.mark_node(s, "active")
            for letter in self.alphabet:
                self.t.set("letter", letter)
                reached = self.closure(self.move(current, letter))
                if reached:  # no arrow at all is left out, rather than leading to an empty set
                    target = self.state_for(reached)
                    if target == k:
                        self.loops[k] += letter
                        self.states[k].note("↺" + self.loops[k])
                    else:
                        self.states[k].set_child(letter, self.states[target])
                for s in reached:
                    self.nfa.mark_node(s, "active" if s in current else self.rest(s))
            for s in current:
                self.nfa.mark_node(s, self.rest(s))
            self.states[k].mark("done")
            k += 1
        self.t.set("letter", None)
        for k in range(len(self.sets)):
            if any(self.accepting[s] for s in self.sets[k]):
                self.states[k].mark("target")


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Accepting")
    t.legend("done", "Processed")
    SubsetConstruction(input, t).build()
