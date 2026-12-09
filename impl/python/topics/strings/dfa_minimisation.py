"""DFA minimisation by Moore's partition refinement: split the states into blocks until no letter can tell two states of a block apart."""

from algoviz import TracedGraph, Tracer


def drawing(labels: list[str], places: list[list[float]], arrows: dict[tuple[int, int], str]) -> dict:
    """A directed graph in the standard shape. Arrows from a state to itself go in its label instead,
    since the drawing cannot show them."""
    nodes = []
    for s in range(len(labels)):
        loop = arrows.get((s, s), "")
        label = labels[s] + (" ↺" + loop if loop else "")
        nodes.append({"label": label, "x": places[s][0], "y": places[s][1]})
    edges = [[u, v] for (u, v) in arrows if u != v]
    return {"directed": True, "nodes": nodes, "edges": edges}


def label_arrows(graph: TracedGraph, arrows: dict[tuple[int, int], str]) -> None:
    for (u, v), letters in arrows.items():
        if u != v:
            graph.label_edge(u, v, ",".join(letters))


class Minimiser:
    """A complete DFA: from every state, one transition on every letter. State 0 is the start."""

    def __init__(self, input: dict, t: Tracer) -> None:
        self.t = t
        self.places = input["nodes"]
        n = len(self.places)
        self.accepting = [False] * n
        for s in input["accept"]:
            self.accepting[s] = True
        self.alphabet = sorted({letter for _, _, letters in input["edges"] for letter in letters})
        self.delta = [[0] * len(self.alphabet) for _ in range(n)]  # delta[s][c]: where letter c leads from s
        arrows: dict[tuple[int, int], str] = {}  # the letters of each arrow, in input order
        for u, v, letters in input["edges"]:
            arrows[(u, v)] = arrows.get((u, v), "") + letters
            for letter in letters:
                self.delta[u][self.alphabet.index(letter)] = v
        self.graph = t.graph("dfa", drawing([str(s) for s in range(n)], self.places, arrows))
        label_arrows(self.graph, arrows)
        for s in range(n):
            if self.accepting[s]:
                self.graph.mark_node(s, "target")
        self.table = t.table("blocks", [str(s) for s in range(n)], ["block"] + self.alphabet)
        self.reachable: list[int] = []

    def find_reachable(self) -> None:
        """Only states that some input can reach matter: walk the transitions from the start."""
        n = len(self.delta)
        seen = [False] * n
        seen[0] = True
        self.reachable = [0]
        head = 0
        while head < len(self.reachable):
            s = self.reachable[head]
            head += 1
            for c in range(len(self.alphabet)):
                v = self.delta[s][c]
                self.graph.inspect(s, v)
                if not seen[v]:
                    seen[v] = True
                    self.reachable.append(v)
        self.reachable.sort()
        for s in range(n):
            if not seen[s]:
                self.graph.mark_node(s, "rejected")

    def refine(self) -> int:
        """Moore's algorithm. Returns the number of blocks in the final partition."""
        # Round 0: accepting states and the rest. Blocks are numbered in order of their first state.
        number: dict[tuple[int, ...], int] = {}
        for s in self.reachable:
            block = number.setdefault((self.accepting[s],), len(number))
            self.table.set(s, 0, block)
            self.graph.set_value(s, block)
        count = len(number)
        self.t.set("blocks", count)
        rounds = 0
        while True:
            rounds += 1
            self.t.set("round", rounds)
            # Where does each letter lead, block by block?
            for s in self.reachable:
                for c in range(len(self.alphabet)):
                    v = self.delta[s][c]
                    self.graph.inspect(s, v)
                    block = self.table.get(v, 0)
                    self.table.set(s, 1 + c, block)
            # States stay together only if they agree on their own block and on every letter's.
            number = {}
            for s in self.reachable:
                signature = []
                for col in range(1 + len(self.alphabet)):
                    signature.append(self.table.get(s, col))
                block = number.setdefault(tuple(signature), len(number))
                self.table.set(s, 0, block)
                self.graph.set_value(s, block)
            if len(number) == count:
                self.t.note(f"Round {rounds} split no block: the {count} blocks are final")
                return count
            self.t.note(f"Round {rounds} split {count} blocks into {len(number)}")
            count = len(number)
            self.t.set("blocks", count)

    def build_minimal(self, count: int) -> TracedGraph:
        """One state per block, placed where its first state is, with the transitions of that state."""
        first = [-1] * count
        members = [""] * count
        for s in self.reachable:
            block = self.table.value(s, 0)
            members[block] += ("," if members[block] else "") + str(s)
            if first[block] < 0:
                first[block] = s
        arrows: dict[tuple[int, int], str] = {}
        for block in range(count):
            for c in range(len(self.alphabet)):
                target = self.table.value(self.delta[first[block]][c], 0)
                arrows[(block, target)] = arrows.get((block, target), "") + self.alphabet[c]
        minimal = self.t.graph("minimal", drawing(members, [self.places[s] for s in first], arrows))
        label_arrows(minimal, arrows)
        for block in range(count):
            if self.accepting[first[block]]:
                minimal.mark_node(block, "target")
        return minimal


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Accepting")
    t.legend("rejected", "Unreachable")
    minimiser = Minimiser(input, t)
    minimiser.find_reachable()
    count = minimiser.refine()
    minimiser.build_minimal(count)
