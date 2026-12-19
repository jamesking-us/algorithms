"""LR parsing: build the SLR(1) table of a grammar from its LR(0) item sets, then parse by shifting
tokens onto a stack and reducing the top of the stack by a rule whenever the table says so."""

from algoviz import TracedNode, TracedText, Tracer


def is_nonterminal(symbol: str) -> bool:
    """Capital letters are nonterminals; every other character is a terminal."""
    return "A" <= symbol <= "Z"


class Table:
    """The SLR(1) parsing table of a grammar.

    The grammar is given as rules (head, body) with a non-empty body; the head of the first is the
    start symbol S. Rule 0, S' -> S, is added in front. An item (rule, dot) is a rule with a mark
    in its body that says how much of it has been read; a state is a set of items.

    `action[state][terminal]` is "s7" (shift and go to state 7), "r3" (reduce by rule 3), "acc" or
    "" (error); `goto[state][nonterminal]` is a state or -1. A cell that would need two different
    actions is a conflict.
    """

    def __init__(self, rules: list[tuple[str, str]], t: Tracer) -> None:
        self.t = t
        start = rules[0][0]
        self.rules = [(start + "'", start)] + rules
        self.terminals: list[str] = []
        self.nonterminals: list[str] = []
        for head, body in rules:
            if len(head) != 1 or not is_nonterminal(head):
                raise ValueError("the head of a rule must be one capital letter")
            if body == "" or "$" in body:
                raise ValueError("the body of a rule must not be empty or contain $, which marks the end of the input")
            if head not in self.nonterminals:
                self.nonterminals.append(head)
        for _, body in rules:
            for symbol in body:
                if not is_nonterminal(symbol) and symbol not in self.terminals:
                    self.terminals.append(symbol)
                if is_nonterminal(symbol) and symbol not in self.nonterminals:
                    raise ValueError(f"{symbol} has no rule")
        self.terminals.append("$")  # the end of the input
        self.states: list[list[tuple[int, int]]] = []
        self.kernels: list[list[tuple[int, int]]] = []
        self.moves: list[list[tuple[str, int]]] = []  # from each state: (symbol, state it leads to)
        self.action: list[list[str]] = []
        self.goto: list[list[int]] = []
        self.conflicts: list[tuple[int, str, str, str]] = []  # (state, terminal, one action, the other)
        self.build_states()
        self.follow = self.follow_sets()

    def rule_text(self, rule: int) -> str:
        return f"{self.rules[rule][0]} → {self.rules[rule][1]}"

    def item_text(self, item: tuple[int, int]) -> str:
        head, body = self.rules[item[0]]
        return f"{head}→{body[:item[1]]}·{body[item[1]:]}"

    def closure(self, kernel: list[tuple[int, int]]) -> list[tuple[int, int]]:
        """A dot before a nonterminal means one of its rules may start here: add each with the dot in front."""
        items = list(kernel)
        k = 0
        while k < len(items):
            rule, dot = items[k]
            k += 1
            body = self.rules[rule][1]
            if dot < len(body) and is_nonterminal(body[dot]):
                for r in range(1, len(self.rules)):
                    if self.rules[r][0] == body[dot] and (r, 0) not in items:
                        items.append((r, 0))
        return items

    def build_states(self) -> None:
        """The LR(0) automaton: from each state, moving the dot over a symbol leads to another state."""
        self.kernels.append([(0, 0)])
        self.states.append(self.closure([(0, 0)]))
        k = 0
        while k < len(self.states):
            items = self.states[k]
            symbols: list[str] = []
            for rule, dot in items:
                body = self.rules[rule][1]
                if dot < len(body) and body[dot] not in symbols:
                    symbols.append(body[dot])
            moves: list[tuple[str, int]] = []
            for symbol in symbols:
                kernel = sorted((rule, dot + 1) for rule, dot in items
                                if dot < len(self.rules[rule][1]) and self.rules[rule][1][dot] == symbol)
                if kernel not in self.kernels:
                    self.kernels.append(kernel)
                    self.states.append(self.closure(kernel))
                moves.append((symbol, self.kernels.index(kernel)))
            self.moves.append(moves)
            k += 1

    def follow_sets(self) -> list[list[bool]]:
        """follow[A][a]: terminal a can come directly after nonterminal A in some sentence.

        No rule has an empty body, so what a symbol can start with is simple: a terminal starts with
        itself, a nonterminal with whatever the first symbol of one of its rules starts with.
        """
        count = len(self.nonterminals)
        first = [[False] * len(self.terminals) for _ in range(count)]
        changed = True
        while changed:
            changed = False
            for head, body in self.rules[1:]:
                a = self.nonterminals.index(head)
                for x in range(len(self.terminals)):
                    starts = (first[self.nonterminals.index(body[0])][x] if is_nonterminal(body[0])
                              else body[0] == self.terminals[x])
                    if starts and not first[a][x]:
                        first[a][x] = True
                        changed = True
        follow = [[False] * len(self.terminals) for _ in range(count)]
        follow[0][len(self.terminals) - 1] = True  # the end of the input can follow the start symbol
        changed = True
        while changed:
            changed = False
            for head, body in self.rules[1:]:
                a = self.nonterminals.index(head)
                for k in range(len(body)):
                    if not is_nonterminal(body[k]):
                        continue
                    b = self.nonterminals.index(body[k])
                    for x in range(len(self.terminals)):
                        if k + 1 == len(body):
                            after = follow[a][x]
                        elif is_nonterminal(body[k + 1]):
                            after = first[self.nonterminals.index(body[k + 1])][x]
                        else:
                            after = body[k + 1] == self.terminals[x]
                        if after and not follow[b][x]:
                            follow[b][x] = True
                            changed = True
        return follow

    def fill(self) -> int:
        """Write the table. A move over a terminal is a shift, a move over a nonterminal a goto, and
        an item with the dot at its end a reduction on every terminal that can follow its head.
        Returns the number of conflicts."""
        rows = [f"{k}: " + "  ".join(self.item_text(item) for item in self.kernels[k])
                for k in range(len(self.states))]
        self.grid = self.t.table("table", rows, self.terminals + self.nonterminals)
        for k in range(len(self.states)):
            self.action.append([""] * len(self.terminals))
            self.goto.append([-1] * len(self.nonterminals))
            for symbol, target in self.moves[k]:
                if is_nonterminal(symbol):
                    column = self.nonterminals.index(symbol)
                    self.goto[k][column] = target
                    self.grid.set(k, len(self.terminals) + column, target)
                else:
                    self.put(k, self.terminals.index(symbol), f"s{target}")
            for rule, dot in self.states[k]:
                if dot < len(self.rules[rule][1]):
                    continue
                if rule == 0:
                    self.put(k, len(self.terminals) - 1, "acc")
                    continue
                a = self.nonterminals.index(self.rules[rule][0])
                for x in range(len(self.terminals)):
                    if self.follow[a][x]:
                        self.put(k, x, f"r{rule}")
        return len(self.conflicts)

    def put(self, state: int, column: int, action: str) -> None:
        """Enter an action. A cell that already holds another one is a conflict; the first stays."""
        existing = self.action[state][column]
        if existing == "":
            self.action[state][column] = action
            self.grid.set_text(state, column, action)
            return
        self.conflicts.append((state, self.terminals[column], existing, action))
        self.grid.set_text(state, column, f"{existing[0]}/{action[0]}")
        self.grid.mark(state, column, "target")
        if existing == "acc":
            both = "accept"
        elif existing[0] == "s":
            both = "shift"
        else:
            both = f"reduce by {self.rule_text(int(existing[1:]))}"
        self.t.note(f"Conflict in state {state} on {self.terminals[column]}: {both}, or reduce by "
                    f"{self.rule_text(int(action[1:]))}? One lookahead token cannot decide")


class Tree:
    """A node of the parse tree: a symbol and, for a nonterminal, the nodes of the rule's body."""

    def __init__(self, symbol: str, kids: "list[Tree]", view: TracedNode) -> None:
        self.symbol = symbol
        self.kids = kids
        self.view = view


class Parser:
    """A shift-reduce parser driven by a table without conflicts."""

    def __init__(self, table: Table, words: TracedText, t: Tracer) -> None:
        self.table = table
        self.words = words  # the input with the end marker $ after it
        self.t = t
        self.error_at = -1
        self.root: Tree | None = None

    def parse(self) -> bool:
        """The state on top of the stack and the next token select an action, until the table says
        accept or has no entry. Returns whether the input is a sentence of the grammar."""
        table, words, t = self.table, self.words, self.t
        states = t.stack("states")
        symbols = t.symbol_stack("symbols")
        nodes = t.nodes("parse tree", "tree")
        forest: list[Tree] = []  # the tree of each symbol on the stack
        states.push(0)
        position = 0
        while True:
            words.pointer("next", position)
            token = words.peek(position)
            state = states.top()
            column = table.terminals.index(token) if token in table.terminals else -1
            action = ""
            if column != -1:
                table.grid.get(state, column)
                action = table.action[state][column]
            if action == "acc":
                self.root = forest[-1]
                self.root.view.mark("done")
                t.note("The whole input has been reduced to the start symbol: accepted")
                return True
            if action == "":
                self.error_at = position
                words.mark(position, "target")
                expected = [table.terminals[x] for x in range(len(table.terminals)) if table.action[state][x] != ""]
                found = "the end of the input" if position == words.size() - 1 else f"'{token}'"
                t.note(f"Syntax error at position {position + 1}: found {found}, expected {' or '.join(expected)}")
                return False
            if action[0] == "s":
                symbols.push(token)
                states.push(int(action[1:]))
                forest.append(Tree(token, [], nodes.create(0, token)))
                words.mark(position, "done")
                position += 1
                continue
            rule = int(action[1:])
            head, body = table.rules[rule]
            t.set("reduce", table.rule_text(rule))
            kids = forest[len(forest) - len(body):]
            for k in range(len(body)):
                symbols.pop()
                states.pop()
                forest.pop()
            parent = Tree(head, kids, nodes.create(0, head))
            for k in range(len(body)):
                parent.view.set_child(str(k), kids[k].view)
            exposed = states.top()
            column = table.nonterminals.index(head)
            table.grid.get(exposed, len(table.terminals) + column)
            symbols.push(head)
            states.push(table.goto[exposed][column])
            forest.append(parent)


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Conflict or syntax error")
    t.legend("done", "Read")
    rules = [(rule[0], rule[1]) for rule in input["rules"]]
    if not rules:
        raise ValueError("a grammar needs at least one rule")
    if "$" in input["input"]:
        raise ValueError("$ marks the end of the input and cannot be part of it")
    words = t.text("input", input["input"] + "$")
    table = Table(rules, t)
    for rule in range(1, len(table.rules)):
        t.set(f"rule {rule}", table.rule_text(rule))
    conflicts = table.fill()
    if conflicts > 0:
        t.note(f"{conflicts} conflict{'' if conflicts == 1 else 's'}: a cell of the table would need two actions, "
               "so the grammar is not SLR(1) and no parser can be built from it")
        t.set("accepted", "no parser")
        return
    parser = Parser(table, words, t)
    accepted = parser.parse()
    t.set("accepted", "yes" if accepted else "no")
