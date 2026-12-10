"""Earley parsing: decide whether a context-free grammar derives a string, filling one chart column of dotted rules per position."""

from algoviz import TracedGrid, TracedText, Tracer
from algoviz.tracer import TracedSymbolStack


def is_nonterminal(symbol: str) -> bool:
    """Capital letters are nonterminals; every other character is a terminal."""
    return "A" <= symbol <= "Z"


class Parser:
    """A grammar given as rules (head, body), where the head is a capital letter and the body a
    non-empty string of symbols. The head of the first rule is the start symbol.

    An item is a rule with a dot in its body, saying how much of the body has been read, and an
    origin, the position where reading the rule began. Column k of the chart holds the items that
    are possible after reading the first k characters. The table has one row for each dotted rule
    and one column for each position; a cell lists the origins of the items it holds.
    """

    def __init__(self, rules: list[tuple[str, str]], words: TracedText, t: Tracer) -> None:
        self.rules = rules
        self.words = words
        self.t = t
        self.n = words.size()
        self.first_row: list[int] = []  # the row of each rule with the dot at the start
        labels: list[str] = []
        for head, body in rules:
            self.first_row.append(len(labels))
            for dot in range(len(body) + 1):
                labels.append(f"{head}→{body[:dot]}·{body[dot:]}")
        self.labels = labels
        self.chart = t.table("chart", labels, [str(k) for k in range(self.n + 1)])
        self.agenda = t.symbol_stack("agenda")
        self.pending: list[tuple[int, int, int]] = []  # the agenda's items as (rule, dot, origin)
        self.columns: list[list[tuple[int, int, int]]] = [[] for _ in range(self.n + 1)]  # items in the order added
        self.origins: list[list[list[int]]] = [[[] for _ in range(self.n + 1)] for _ in labels]  # by row, then column

    def row(self, rule: int, dot: int) -> int:
        return self.first_row[rule] + dot

    def name(self, rule: int, dot: int, origin: int) -> str:
        return f"({self.labels[self.row(rule, dot)]}, {origin})"

    def add(self, rule: int, dot: int, origin: int, column: int, current: int) -> None:
        """Put an item into a column of the chart, unless it is there already."""
        row = self.row(rule, dot)
        if origin in self.origins[row][column]:
            return
        self.origins[row][column].append(origin)
        self.columns[column].append((rule, dot, origin))
        self.chart.set_text(row, column, ",".join(str(o) for o in sorted(self.origins[row][column])))
        if column == current:
            self.agenda.push(self.name(rule, dot, origin))
            self.pending.append((rule, dot, origin))

    def parse(self) -> bool:
        start = self.rules[0][0]
        for r in range(len(self.rules)):
            if self.rules[r][0] == start:
                self.add(r, 0, 0, 0, 0)
        for k in range(self.n + 1):
            if k > 0:
                self.words.pointer("k", k)
                for rule, dot, origin in self.columns[k]:  # the items the scans put here wait their turn
                    self.agenda.push(self.name(rule, dot, origin))
                    self.pending.append((rule, dot, origin))
            while not self.agenda.empty():
                self.agenda.pop()
                rule, dot, origin = self.pending.pop()
                row = self.row(rule, dot)
                self.chart.mark(row, k, "active")
                body = self.rules[rule][1]
                if dot == len(body):
                    self.complete(rule, origin, k)
                elif is_nonterminal(body[dot]):
                    self.predict(body[dot], k)
                elif k < self.n:
                    self.scan(rule, dot, origin, k)
                self.chart.mark(row, k, "visited")
            if k < self.n:
                if not self.columns[k + 1]:
                    self.words.mark(k, "rejected")
                    self.t.note(f"No item in column {k} can read '{self.words.peek(k)}': the input is rejected there")
                    return False
                self.words.mark(k, "done")
        return self.accept(start)

    def predict(self, symbol: str, k: int) -> None:
        """The dot is before a nonterminal: every rule for it may begin here."""
        for r in range(len(self.rules)):
            if self.rules[r][0] == symbol:
                self.add(r, 0, k, k, k)

    def scan(self, rule: int, dot: int, origin: int, k: int) -> None:
        """The dot is before a terminal: if the next character is that terminal, step over it into the next column."""
        if self.words.get(k) == self.rules[rule][1][dot]:
            self.add(rule, dot + 1, origin, k + 1, k)

    def complete(self, rule: int, origin: int, k: int) -> None:
        """A rule was read in full from `origin` to k: every item at `origin` waiting for its head steps over it."""
        head = self.rules[rule][0]
        for waiting, dot, start in list(self.columns[origin]):
            body = self.rules[waiting][1]
            if dot < len(body) and body[dot] == head:
                self.chart.get(self.row(waiting, dot), origin)
                self.add(waiting, dot + 1, start, k, k)

    def accept(self, start: str) -> bool:
        """Accepted if the last column holds a rule for the start symbol read in full from position 0."""
        accepted = False
        for r in range(len(self.rules)):
            row = self.row(r, len(self.rules[r][1]))
            if self.rules[r][0] == start and 0 in self.origins[row][self.n]:
                self.chart.mark(row, self.n, "path")
                accepted = True
        if accepted:
            self.t.note(f"Column {self.n} holds a rule for {start} read in full from position 0: the input is accepted")
        else:
            self.t.note(f"Column {self.n} holds no rule for {start} read in full from position 0: the input is rejected")
        return accepted


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Being processed")
    t.legend("visited", "Processed")
    t.legend("path", "Accepting item")
    rules = [(rule[0], rule[1]) for rule in input["rules"]]
    words = t.text("input", input["input"])
    parser = Parser(rules, words, t)
    accepted = parser.parse()
    t.set("accepted", "yes" if accepted else "no")
