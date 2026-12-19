"""E-graphs and equality saturation: keep every form of an expression that the rewrite rules can reach
in one shared structure, instead of committing to one rewrite at a time, and then pick the cheapest."""

from algoviz import TracedGrid, Tracer

UNKNOWN = 1_000_000  # the cost of a class no term has been found for yet


class Term:
    """An expression or a pattern: an operator with arguments, or a leaf. A leaf whose name starts
    with `?` is a pattern variable, which matches anything."""

    def __init__(self, op: str, kids: "list[Term]") -> None:
        self.op = op
        self.kids = kids


def read(tokens: list[str], at: int) -> tuple[Term, int]:
    """The term that starts at token `at`, and the index of the token after it."""
    if at >= len(tokens) or tokens[at] == ")":
        raise ValueError("a term is missing")
    if tokens[at] != "(":
        return Term(tokens[at], []), at + 1
    if at + 1 >= len(tokens) or tokens[at + 1] in ("(", ")"):
        raise ValueError("an operator is missing")
    term = Term(tokens[at + 1], [])
    at += 2
    while at < len(tokens) and tokens[at] != ")":
        kid, at = read(tokens, at)
        term.kids.append(kid)
    if at == len(tokens):
        raise ValueError("a closing bracket is missing")
    return term, at + 1


def parse(source: str) -> Term:
    """`(* a 2)` is a * 2: an operator and then its arguments, in brackets. A bare word is a leaf."""
    tokens = source.replace("(", " ( ").replace(")", " ) ").split()
    term, used = read(tokens, 0)
    if used != len(tokens):
        raise ValueError("there is text after the end of the term")
    return term


def show(term: Term) -> str:
    if not term.kids:
        return term.op
    parts = [show(kid) if not kid.kids else f"({show(kid)})" for kid in term.kids]
    return f" {term.op} ".join(parts)


def same(a: Term, b: Term) -> bool:
    return a.op == b.op and len(a.kids) == len(b.kids) and all(same(x, y) for x, y in zip(a.kids, b.kids))


class Rule:
    def __init__(self, name: str, lhs: Term, rhs: Term) -> None:
        self.name = name
        self.lhs = lhs
        self.rhs = rhs


def cost_of(op: str, costs: dict) -> int:
    """What one operator costs; anything the table does not list, such as a leaf, costs 1."""
    return costs.get(op, 1)


def term_cost(term: Term, costs: dict) -> int:
    return cost_of(term.op, costs) + sum(term_cost(kid, costs) for kid in term.kids)


def term_size(term: Term) -> int:
    """The number of operators and leaves in a term."""
    return 1 + sum(term_size(kid) for kid in term.kids)


# -- rewriting one term at a time ------------------------------------------------------


def match_term(pattern: Term, term: Term, bound: dict[str, Term]) -> bool:
    """Whether the pattern fits the term, binding the pattern's variables in `bound`."""
    if pattern.op.startswith("?"):
        if pattern.op in bound:
            return same(bound[pattern.op], term)
        bound[pattern.op] = term
        return True
    if pattern.op != term.op or len(pattern.kids) != len(term.kids):
        return False
    return all(match_term(p, k, bound) for p, k in zip(pattern.kids, term.kids))


def substitute(pattern: Term, bound: dict[str, Term]) -> Term:
    if pattern.op.startswith("?"):
        return bound[pattern.op]
    return Term(pattern.op, [substitute(kid, bound) for kid in pattern.kids])


def rewrite_first(term: Term, rule: Rule) -> Term | None:
    """Apply the rule at the first place it fits, looking at a term before its arguments."""
    bound: dict[str, Term] = {}
    if match_term(rule.lhs, term, bound):
        return substitute(rule.rhs, bound)
    for k in range(len(term.kids)):
        changed = rewrite_first(term.kids[k], rule)
        if changed is not None:
            return Term(term.op, term.kids[:k] + [changed] + term.kids[k + 1:])
    return None


def greedy(term: Term, rules: list[Rule], max_steps: int, t: Tracer) -> Term:
    """Rewrite destructively: at each step apply the first rule in the list that fits anywhere, and
    forget the term it replaced. Stops when no rule fits or after `max_steps` steps."""
    strip = t.text("rewriting", show(term).replace(" ", ""))
    for step in range(1, max_steps + 1):
        changed = None
        for rule in rules:
            changed = rewrite_first(term, rule)
            if changed is not None:
                t.set("greedy step", f"{step}: {rule.name}")
                break
        if changed is None:
            t.note(f"No rule fits {show(term)}: rewriting one step at a time ends here")
            return term
        strip.splice(0, strip.size(), show(changed).replace(" ", ""))
        term = changed
    t.note(f"Stopped after {max_steps} steps with a rule still fitting")
    return term


# -- the e-graph -----------------------------------------------------------------------


class EGraph:
    """E-nodes grouped into e-classes of equal terms.

    E-node i has an operator and argument classes. `parent` is a union-find forest over the node
    numbers: a class is named by the smallest node in it, and `find(i)` gives the class of node i.
    `memo` maps an operator with its argument classes to the node that already stands for it, so
    the same term is never stored twice (hash-consing).
    """

    def __init__(self, costs: dict, max_nodes: int, t: Tracer) -> None:
        self.t = t
        self.costs = costs
        self.max_nodes = max_nodes
        self.op: list[str] = []
        self.args: list[list[int]] = []
        self.parent: list[int] = []
        self.alive: list[bool] = []  # False for a node that has become a copy of an earlier one
        self.shown: list[int] = []  # the class each row of the table shows
        self.memo: dict[str, int] = {}
        self.full = False
        self.table: TracedGrid = t.table("e-nodes", [], ["class", "cost"])

    def size(self) -> int:
        return len(self.op)

    def find(self, a: int) -> int:
        while self.parent[a] != a:
            self.parent[a] = self.parent[self.parent[a]]
            a = self.parent[a]
        return a

    def key(self, op: str, args: list[int]) -> str:
        return op + "(" + ",".join(str(self.find(a)) for a in args) + ")"

    def add(self, op: str, args: list[int]) -> int:
        """The class of the term `op(args)`, adding a node for it unless one exists. Returns -1 when
        the graph is full."""
        key = self.key(op, args)
        if key in self.memo:
            return self.find(self.memo[key])
        if self.size() == self.max_nodes:
            self.full = True
            return -1
        node = self.size()
        self.op.append(op)
        self.args.append([self.find(a) for a in args])
        self.parent.append(node)
        self.alive.append(True)
        self.shown.append(node)
        self.memo[key] = node
        label = op if not args else f" {op} ".join(f"e{a}" for a in self.args[node])
        self.table.add_row(f"e{node}: {label}")
        self.table.set(node, 0, node)
        return node

    def add_term(self, term: Term) -> int:
        return self.add(term.op, [self.add_term(kid) for kid in term.kids])

    def union(self, a: int, b: int) -> bool:
        """Declare two classes equal. Returns False if they already were."""
        a, b = self.find(a), self.find(b)
        if a == b:
            return False
        root, other = min(a, b), max(a, b)
        self.parent[other] = root
        for node in range(self.size()):
            if self.shown[node] != self.find(node):
                self.shown[node] = self.find(node)
                self.table.set(node, 0, self.shown[node])
        return True

    def rebuild(self) -> None:
        """Restore the invariant after unions: two nodes with the same operator and equal argument
        classes are the same term, so their classes are merged and the later node is retired."""
        changed = True
        while changed:
            changed = False
            memo: dict[str, int] = {}
            for node in range(self.size()):
                if not self.alive[node]:
                    continue
                key = self.key(self.op[node], self.args[node])
                if key not in memo:
                    memo[key] = node
                    continue
                self.alive[node] = False
                self.table.mark(node, 0, "rejected")
                if self.union(memo[key], node):
                    changed = True
            self.memo = memo

    def match(self, pattern: Term, cls: int, bound: dict[str, int]) -> list[dict[str, int]]:
        """Every way the pattern fits some term of the class, as bindings of its variables to classes."""
        cls = self.find(cls)
        if pattern.op.startswith("?"):
            if pattern.op in bound:
                return [bound] if self.find(bound[pattern.op]) == cls else []
            extended = dict(bound)
            extended[pattern.op] = cls
            return [extended]
        found: list[dict[str, int]] = []
        for node in range(self.size()):
            if not self.alive[node] or self.find(node) != cls:
                continue
            if self.op[node] != pattern.op or len(self.args[node]) != len(pattern.kids):
                continue
            partial = [bound]
            for k in range(len(pattern.kids)):
                extended_all: list[dict[str, int]] = []
                for bindings in partial:
                    extended_all.extend(self.match(pattern.kids[k], self.args[node][k], bindings))
                partial = extended_all
            found.extend(partial)
        return found

    def instantiate(self, pattern: Term, bound: dict[str, int]) -> int:
        """Add the pattern with its variables filled in. Returns its class, or -1 if the graph is full."""
        if pattern.op.startswith("?"):
            return bound[pattern.op]
        args: list[int] = []
        for kid in pattern.kids:
            arg = self.instantiate(kid, bound)
            if arg == -1:
                return -1
            args.append(arg)
        return self.add(pattern.op, args)

    def saturate(self, rules: list[Rule], rule_table: TracedGrid, max_iterations: int) -> bool:
        """Apply every rule everywhere it fits, adding the result beside what it matched instead of
        in its place, until a round adds nothing. Returns False if a limit stopped it first."""
        merges = [0] * len(rules)
        shown = [-1] * len(rules)
        for iteration in range(1, max_iterations + 1):
            self.t.set("iteration", iteration)
            matches: list[tuple[int, int, dict[str, int]]] = []
            for r in range(len(rules)):
                count = 0
                for cls in range(self.size()):
                    if self.find(cls) == cls:
                        for bindings in self.match(rules[r].lhs, cls, {}):
                            matches.append((r, cls, bindings))
                            count += 1
                if count != shown[r]:
                    shown[r] = count
                    rule_table.set(r, 0, count)
            before = self.size()
            merged = False
            for r, cls, bindings in matches:  # all matches were found before anything is changed
                result = self.instantiate(rules[r].rhs, bindings)
                if result == -1:
                    break
                if self.union(cls, result):
                    merged = True
                    merges[r] += 1
                    rule_table.set(r, 1, merges[r])
            self.rebuild()
            self.t.set("e-nodes", self.size())
            if self.full:
                return False
            if self.size() == before and not merged:
                return True
        return False

    def extract(self, root: int) -> Term:
        """The cheapest term of a class. The cost of a node is its operator's cost plus the cost of
        the cheapest term of each argument class; repeat until no class gets cheaper."""
        best = [UNKNOWN] * self.size()  # by class: the cost of its cheapest term, and the node at its top
        choice = [-1] * self.size()
        node_cost = [UNKNOWN] * self.size()
        changed = True
        while changed:
            changed = False
            for node in range(self.size()):
                if not self.alive[node]:
                    continue
                cost = cost_of(self.op[node], self.costs)
                for arg in self.args[node]:
                    cost = min(UNKNOWN, cost + best[self.find(arg)])
                node_cost[node] = cost
                cls = self.find(node)
                if cost < best[cls]:
                    best[cls] = cost
                    choice[cls] = node
                    changed = True
        for node in range(self.size()):
            if self.alive[node] and node_cost[node] < UNKNOWN:
                self.table.set(node, 1, node_cost[node])
        return self.build(self.find(root), choice)

    def build(self, cls: int, choice: list[int]) -> Term:
        node = choice[cls]
        self.table.mark(node, 1, "path")
        return Term(self.op[node], [self.build(self.find(arg), choice) for arg in self.args[node]])


def run(input: dict, t: Tracer) -> None:
    t.legend("rejected", "Copy of an earlier node")
    t.legend("path", "In the cheapest term")
    expression = parse(input["expression"])
    rules = [Rule(rule["name"], parse(rule["lhs"]), parse(rule["rhs"])) for rule in input["rules"]]
    costs = input["costs"]
    if term_size(expression) > input["max_nodes"]:
        raise ValueError("max_nodes is too small to hold the expression")
    rule_table = t.table("rules", [f"{rule.name}: {show(rule.lhs)} => {show(rule.rhs)}" for rule in rules],
                         ["matches", "merges"])
    t.set("start cost", term_cost(expression, costs))
    stuck = greedy(expression, rules, input["max_greedy_steps"], t)
    t.set("greedy cost", term_cost(stuck, costs))

    graph = EGraph(costs, input["max_nodes"], t)
    root = graph.add_term(expression)
    saturated = graph.saturate(rules, rule_table, input["max_iterations"])
    if saturated:
        t.note(f"A whole round added nothing: the e-graph is saturated with {graph.size()} e-nodes, and holds "
               "every form the rules can reach")
    else:
        t.note(f"Stopped at the limit with {graph.size()} e-nodes and rules still adding more: the answer is "
               "the best form found so far, not the best there is")
    best = graph.extract(root)
    t.set("best", show(best))
    t.set("best cost", term_cost(best, costs))
