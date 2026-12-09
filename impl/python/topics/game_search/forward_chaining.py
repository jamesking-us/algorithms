"""Forward and backward chaining: derive a goal from facts and if-then rules, from the facts up or from the goal down."""

from algoviz import TracedGraph, Tracer


class Rules:
    """Horn rules "if all of these, then that" over named symbols, drawn as an AND-OR graph.

    Symbols are the first nodes, then one node per rule. Every premise has an arrow into its
    rule, and every rule an arrow to its conclusion.
    """

    def __init__(self, input: dict) -> None:
        self.names = [symbol["label"] for symbol in input["symbols"]]
        self.premises = [[self.names.index(name) for name in rule["if"]] for rule in input["rules"]]
        self.conclusion = [self.names.index(rule["then"]) for rule in input["rules"]]
        self.facts = [self.names.index(name) for name in input["facts"]]
        self.is_fact = [False] * len(self.names)
        for fact in self.facts:
            self.is_fact[fact] = True
        self.goal = self.names.index(input["goal"])

    def node(self, rule: int) -> int:
        """The graph node of a rule."""
        return len(self.names) + rule

    def drawing(self, input: dict) -> dict:
        nodes = [{"label": s["label"], "x": s["x"], "y": s["y"]} for s in input["symbols"]]
        edges = []
        for r, rule in enumerate(input["rules"]):
            nodes.append({"label": f"r{r + 1}", "x": rule["x"], "y": rule["y"]})
            for p in self.premises[r]:
                edges.append([p, self.node(r)])
            edges.append([self.node(r), self.conclusion[r]])
        return {"directed": True, "nodes": nodes, "edges": edges}

    def show_proof(self, graph: TracedGraph, symbol: int, used: list[int]) -> None:
        """Mark the rules that derived a symbol, all the way down to the facts."""
        graph.mark_node(symbol, "path")
        r = used[symbol]
        if r == -1:
            return  # a fact
        graph.mark_edge(self.node(r), symbol, "path")
        graph.mark_node(self.node(r), "path")
        for p in self.premises[r]:
            graph.mark_edge(p, self.node(r), "path")
            self.show_proof(graph, p, used)


def forward_chaining(rules: Rules, graph: TracedGraph, t: Tracer) -> bool:
    """Fire every rule whose premises are all known, until the goal is derived or nothing new follows.

    Each rule keeps a count of its premises not yet known; the agenda holds symbols known to be
    true but not yet used.
    """
    count = [len(p) for p in rules.premises]
    for r in range(len(count)):
        graph.set_value(rules.node(r), count[r])
    known = [False] * len(rules.names)
    used = [-1] * len(rules.names)  # the rule that first derived each symbol
    agenda = t.queue("agenda", of="rules")
    for fact in rules.facts:
        agenda.push(fact)
        graph.mark_node(fact, "frontier")
    while not agenda.empty():
        p = agenda.pop()
        if p == rules.goal:
            known[p] = True
            t.note(f"{rules.names[p]} is on the agenda: the goal follows from the facts")
            rules.show_proof(graph, p, used)
            return True
        if known[p]:
            continue
        known[p] = True
        graph.mark_node(p, "done")
        for rule_node in graph.neighbors(p):
            r = rule_node - len(rules.names)
            count[r] -= 1
            graph.set_value(rule_node, count[r])
            if count[r] == 0:
                # Every premise is known: the rule fires and its conclusion joins the agenda.
                q = rules.conclusion[r]
                graph.mark_node(rule_node, "done")
                graph.mark_edge(rule_node, q, "done")
                if used[q] == -1 and not rules.is_fact[q]:
                    used[q] = r
                agenda.push(q)
                graph.mark_node(q, "frontier")
    t.note(f"The agenda is empty and {rules.names[rules.goal]} was never derived: it does not follow")
    return False


class BackwardChaining:
    """Work down from the goal: a symbol holds if it is a fact, or if some rule concludes it and
    every premise of that rule holds. A symbol already being proved further up is not tried again."""

    def __init__(self, rules: Rules, graph: TracedGraph, t: Tracer) -> None:
        self.rules = rules
        self.graph = graph
        self.t = t
        self.known = [False] * len(rules.names)
        self.used = [-1] * len(rules.names)
        self.open = [False] * len(rules.names)  # symbols on the stack of goals
        self.goals = t.stack("goals", of="rules")
        for fact in rules.facts:
            self.known[fact] = True
            graph.mark_node(fact, "done")

    def prove(self, q: int) -> bool:
        rules, graph = self.rules, self.graph
        if self.known[q]:
            return True
        if self.open[q]:
            self.t.note(f"{rules.names[q]} is already being proved further up: going round a loop proves nothing")
            return False
        self.t.enter("prove", goal=rules.names[q])
        self.open[q] = True
        self.goals.push(q)
        graph.mark_node(q, "active")
        for r in range(len(rules.premises)):
            if rules.conclusion[r] != q:
                continue
            graph.inspect(rules.node(r), q)
            graph.mark_node(rules.node(r), "frontier")
            holds = True
            for p in rules.premises[r]:
                if not self.prove(p):
                    holds = False
                    break
            if holds:
                self.known[q] = True
                self.used[q] = r
                graph.mark_node(rules.node(r), "done")
                graph.mark_edge(rules.node(r), q, "done")
                graph.mark_node(q, "done")
                break
            graph.mark_node(rules.node(r), "rejected")
        if not self.known[q]:
            graph.mark_node(q, "rejected")
        self.goals.pop()
        self.open[q] = False
        self.t.exit()
        return self.known[q]


def solve(input: dict, t: Tracer) -> bool:
    """Whether the goal follows from the facts and rules, by the method the input names."""
    rules = Rules(input)
    graph = t.graph("rules", rules.drawing(input))
    graph.mark_node(rules.goal, "target")
    if input["method"] == "forward":
        return forward_chaining(rules, graph, t)
    backward = BackwardChaining(rules, graph, t)
    if backward.prove(rules.goal):
        t.note(f"{rules.names[rules.goal]} is proved: the goal follows from the facts")
        rules.show_proof(graph, rules.goal, backward.used)
        return True
    t.note(f"Every rule for {rules.names[rules.goal]} failed: it does not follow")
    return False


def run(input: dict, t: Tracer) -> None:
    solve(input, t)
