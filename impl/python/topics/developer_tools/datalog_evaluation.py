"""Datalog evaluation: derive everything that follows from facts and rules, bottom-up. Naive evaluation
applies every rule to all facts each round; semi-naive evaluation only joins with the facts that are new."""

from algoviz import TracedGraph, TracedGrid, Tracer


class Atom:
    """relation(term, ...). A term is the number of a constant, or -1 - v for variable number v."""

    def __init__(self, relation: int, terms: list[int]) -> None:
        self.relation = relation
        self.terms = terms


class Rule:
    """head :- body. Every variable of the head also appears in the body."""

    def __init__(self, head: Atom, body: list[Atom], variables: int) -> None:
        self.head = head
        self.body = body
        self.variables = variables


class Engine:
    """Facts and rules about the functions of a call graph.

    Constants are the nodes of the graph and an edge u -> v is the fact edge_relation(u, v).
    `facts[r]` lists the tuples of relation r in the order they were added; a relation is derived
    if it is the head of some rule. Derived relations with two columns are shown as tables, those
    with one column as marks on the nodes.
    """

    def __init__(self, graph: TracedGraph, input: dict, t: Tracer) -> None:
        self.graph = graph
        self.t = t
        self.n = graph.size()
        self.relations: list[str] = []
        self.arity: list[int] = []
        self.base: list[list[list[int]]] = []  # the facts given, by relation
        self.edge_relation = self.relation(input["edge_relation"], 2)
        for u, v, _ in graph.edges():
            if [u, v] not in self.base[self.edge_relation]:
                self.base[self.edge_relation].append([u, v])
        for fact in input["facts"]:
            r = self.relation(fact[0], len(fact) - 1)
            constants = [self.constant(name) for name in fact[1:]]
            if constants not in self.base[r]:  # a relation is a set: a fact given twice counts once
                self.base[r].append(constants)
        self.rules: list[Rule] = []
        self.rule_text: list[str] = []
        for spec in input["rules"]:
            names: list[str] = []
            body = [self.atom(part, names) for part in spec["body"]]
            bound = len(names)
            head = self.atom(spec["head"], names)
            if len(names) > bound:
                raise ValueError("a variable of the head must appear in the body")
            self.rules.append(Rule(head, body, len(names)))
            self.rule_text.append(f"{self.text(spec['head'])} :- {', '.join(self.text(part) for part in spec['body'])}")
        self.query_names: list[str] = []  # the variables of the query
        self.query = self.atom(input["query"], self.query_names)
        self.derived = [False] * len(self.relations)
        for rule in self.rules:
            self.derived[rule.head.relation] = True
        labels = [graph.label(u) for u in range(self.n)]
        self.tables: list[TracedGrid | None] = [None] * len(self.relations)
        for r in range(len(self.relations)):
            if self.derived[r] and self.arity[r] == 2:
                self.tables[r] = t.table(self.relations[r], labels, labels)
            if not self.derived[r] and self.arity[r] == 1:
                for fact in self.base[r]:
                    graph.mark_node(fact[0], "target")
        self.facts: list[list[list[int]]] = []
        self.firings = t.table("rule firings", [], input["methods"])
        self.rounds_shown = 0

    def relation(self, name: str, arity: int) -> int:
        if name not in self.relations:
            self.relations.append(name)
            self.arity.append(arity)
            self.base.append([])
        r = self.relations.index(name)
        if self.arity[r] != arity:
            raise ValueError(f"{name} is used with {arity} and with {self.arity[r]} terms")
        return r

    def constant(self, name: str) -> int:
        for u in range(self.n):
            if self.graph.label(u) == name:
                return u
        raise ValueError(f"{name} is not a function of the graph")

    def atom(self, source: list[str], names: list[str]) -> Atom:
        """An atom from ["reaches", "X", "wipe"]: a term that starts with a capital is a variable."""
        terms: list[int] = []
        for term in source[1:]:
            if "A" <= term[0] <= "Z":
                if term not in names:
                    names.append(term)
                terms.append(-1 - names.index(term))
            else:
                terms.append(self.constant(term))
        return Atom(self.relation(source[0], len(source) - 1), terms)

    def text(self, source: list[str]) -> str:
        return f"{source[0]}({', '.join(source[1:])})"

    def matches(self, rule: Rule, ranges: list[tuple[int, int]]) -> list[list[int]]:
        """Every way to satisfy the body of a rule, as the values of its variables. Body atom k may
        only use the facts of its relation numbered ranges[k][0] up to ranges[k][1]."""
        partial: list[list[int]] = [[-1] * rule.variables]
        for k in range(len(rule.body)):
            atom = rule.body[k]
            extended: list[list[int]] = []
            for binding in partial:
                for index in range(ranges[k][0], ranges[k][1]):
                    fact = self.facts[atom.relation][index]
                    values = list(binding)
                    fits = True
                    for position in range(len(fact)):
                        term = atom.terms[position]
                        if term >= 0:
                            fits = term == fact[position]
                        elif values[-1 - term] == -1:
                            values[-1 - term] = fact[position]
                        else:
                            fits = values[-1 - term] == fact[position]
                        if not fits:
                            break
                    if fits:
                        extended.append(values)
            partial = extended
        return partial

    def fire(self, rule: Rule, values: list[int], round: int, fresh: list[list[list[int]]], again: bool) -> None:
        """One firing: the body is satisfied, so the head follows. It is new only if it is neither a
        known fact nor already derived in this round."""
        for atom in rule.body:
            if atom.relation == self.edge_relation:
                u, v = [term if term >= 0 else values[-1 - term] for term in atom.terms]
                self.graph.inspect(u, v)
                break
        r = rule.head.relation
        fact = [term if term >= 0 else values[-1 - term] for term in rule.head.terms]
        table = self.tables[r]
        if fact in self.facts[r] or fact in fresh[r]:
            if table is not None:
                table.get(fact[0], fact[1])  # derived before: this firing was wasted work
            return
        fresh[r].append(fact)
        if table is not None:
            if again:
                table.mark(fact[0], fact[1], "done")
            else:
                table.set(fact[0], fact[1], round)
        elif self.arity[r] == 1:
            self.graph.mark_node(fact[0], "frontier")

    def record(self, round: int, column: int, count: int) -> None:
        """Write the number of firings of a round into the table of counts."""
        if round > self.rounds_shown:
            self.firings.add_row(f"round {round}")
            self.rounds_shown = round
        self.firings.set(round - 1, column, count)

    def evaluate(self, semi_naive: bool, column: int) -> int:
        """Apply the rules round after round until a round derives nothing new. Returns the number
        of rule firings.

        Naive: every body atom ranges over all facts known at the start of the round. Semi-naive:
        a rule is run once for each body atom, with that atom restricted to the facts derived in
        the round before, the atoms before it over all facts and the atoms after it over the older
        facts only, so that no combination of facts is ever joined twice.
        """
        self.facts = [list(facts) for facts in self.base]
        old = [0] * len(self.relations)  # facts numbered below old[r] were known before the last round
        total = 0
        round = 0
        while True:
            round += 1
            self.t.set("round", round)
            known = [len(facts) for facts in self.facts]
            fresh: list[list[list[int]]] = [[] for _ in self.relations]
            count = 0
            for rule in self.rules:
                if not semi_naive:
                    ranges = [(0, known[atom.relation]) for atom in rule.body]
                    for values in self.matches(rule, ranges):
                        count += 1
                        self.fire(rule, values, round, fresh, column > 0)
                    continue
                for new in range(len(rule.body)):
                    ranges = []
                    for k in range(len(rule.body)):
                        r = rule.body[k].relation
                        if k < new:
                            ranges.append((0, known[r]))
                        elif k == new:
                            ranges.append((old[r], known[r]))
                        else:
                            ranges.append((0, old[r]))
                    for values in self.matches(rule, ranges):
                        count += 1
                        self.fire(rule, values, round, fresh, column > 0)
            self.record(round, column, count)
            total += count
            added = 0
            for r in range(len(self.relations)):
                old[r] = known[r]
                self.facts[r].extend(fresh[r])
                added += len(fresh[r])
            if added == 0:
                break
        self.t.set("round", None)
        return total

    def answer(self) -> list[str]:
        """The facts that fit the query, as the values of its variables."""
        atom = self.query
        answers: list[str] = []
        for fact in self.facts[atom.relation]:
            values = [-1] * len(self.query_names)
            fits = True
            for position in range(len(fact)):
                term = atom.terms[position]
                if term >= 0:
                    fits = fits and term == fact[position]
                elif values[-1 - term] == -1:
                    values[-1 - term] = fact[position]
                else:
                    fits = fits and values[-1 - term] == fact[position]
            if not fits:
                continue
            if self.tables[atom.relation] is not None:
                self.tables[atom.relation].mark(fact[0], fact[1], "path")
            if values:
                self.graph.mark_node(values[0], "path")
            answers.append(" ".join(self.graph.label(value) for value in values))
        return answers


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Derived fact about the function")
    t.legend("done", "Derived again by the second method")
    t.legend("path", "Answers the query")
    graph = t.graph("functions", input["functions"])
    engine = Engine(graph, input, t)
    for fact in input["facts"]:
        if len(fact) == 2:
            t.legend("target", f"{fact[0]} (given)")
            break
    for k in range(len(engine.rule_text)):
        t.set(f"rule {k + 1}", engine.rule_text[k])
    totals: list[int] = []
    for column in range(len(input["methods"])):
        method = input["methods"][column]
        if column > 0:
            t.note(f"The same facts and rules again, this time {method}: a cell is marked when its fact is derived")
        totals.append(engine.evaluate(method == "semi-naive", column))
    row = engine.firings.add_row("total")
    for column in range(len(totals)):
        engine.firings.set(row, column, totals[column])
    answers = engine.answer()
    query = engine.text(input["query"])
    if not answers:
        t.note(f"{query} holds for nothing")
    elif answers[0] == "":
        t.note(f"{query} holds")
    else:
        t.note(f"{query} holds for {', '.join(answers)}")
    if len(totals) == 2:
        t.note(f"Both methods derive the same facts in the same rounds: {input['methods'][0]} fired rules "
               f"{totals[0]} times, {input['methods'][1]} {totals[1]} times")
