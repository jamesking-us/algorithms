"""Log template mining with a Drain-style parse tree. Each log line is split into tokens and routed
down a tree of fixed depth: first by its number of tokens, then by its first few tokens (a token
holding a digit is routed as the wildcard <*>, since it is probably a variable). The leaf it reaches
holds a short list of templates of that length. The line joins the most similar template if the share
of positions where the two agree reaches a threshold, and every position where they differ becomes
<*>; otherwise the line starts a new template. Wildcards in a template count as neither agreeing nor
differing, as in the original algorithm."""

from algoviz import Tracer

WILDCARD = "<*>"
LINE, TEMPLATE = 0, 1  # the rows of the comparison table


def has_digit(token: str) -> bool:
    return any("0" <= ch <= "9" for ch in token)


def similarity(template: list[str], tokens: list[str]) -> tuple[int, int]:
    """How many positions agree, and how many of the template's tokens are wildcards."""
    same = 0
    wildcards = 0
    for a, b in zip(template, tokens):
        if a == WILDCARD:
            wildcards += 1
        elif a == b:
            same += 1
    return same, wildcards


class Miner:
    def __init__(self, depth: int, threshold: int, width: int, t: Tracer) -> None:
        self.depth = depth  # how many leading tokens route a line
        self.threshold = threshold  # in percent
        self.t = t
        self.tree = t.empty_graph("parse tree", True, "layers-down")
        self.root = self.tree.add_node("root")
        self.children: dict[int, dict[str, int]] = {self.root: {}}  # tree node -> key -> child
        self.groups: dict[int, list[int]] = {}  # leaf node -> the templates in it
        self.templates: list[list[str]] = []
        self.counts: list[int] = []
        self.template_node: list[int] = []  # the tree node drawn for each template
        self.compare = t.table("compare", ["line", "template"], [str(k + 1) for k in range(width)])
        self.shown = [[""] * width, [""] * width]
        self.marks = [["idle"] * width, ["idle"] * width]
        self.lit: list[int] = []  # the tree nodes marked for the current line
        self.split_noted = False
        self.shown_template: str | None = None  # the template the variables show

    def show_row(self, row: int, tokens: list[str]) -> None:
        """Put tokens in one row of the comparison table, changing only cells that differ."""
        for k in range(len(self.shown[row])):
            text = tokens[k] if k < len(tokens) else ""
            if text != self.shown[row][k]:
                if text == "":
                    self.compare.clear(row, k)
                else:
                    self.compare.set_text(row, k, text)
                self.shown[row][k] = text
            if text == "":
                self.mark_cell(row, k, "idle")

    def show_template(self, number: int) -> None:
        """Show template `number` (-1 for none) in the variables, if it changes."""
        text = None if number < 0 else f"T{number + 1}: {' '.join(self.templates[number])}"
        if text != self.shown_template:
            self.t.set("template", text)
            self.shown_template = text

    def mark_cell(self, row: int, k: int, state: str) -> None:
        if self.marks[row][k] != state:
            self.compare.mark(row, k, state)
            self.marks[row][k] = state

    def light(self, node: int) -> None:
        self.tree.mark_node(node, "active")
        self.lit.append(node)

    def child(self, node: int, key: str) -> int:
        """The child of a tree node under `key`, made if it is new."""
        if key not in self.children[node]:
            made = self.tree.add_node(key)
            self.tree.add_edge(node, made)
            self.children[node][key] = made
            self.children[made] = {}
        return self.children[node][key]

    def route(self, tokens: list[str]) -> int:
        """Walk from the root to the leaf for these tokens, making nodes as needed."""
        key = f"len {len(tokens)}"
        if key not in self.children[self.root] and self.templates:
            self.t.note(f"The first line with {len(tokens)} tokens: it can only join a template of the same length")
        node = self.child(self.root, key)
        self.light(node)
        for token in tokens[:self.depth]:
            node = self.child(node, WILDCARD if has_digit(token) else token)
            self.light(node)
        self.groups.setdefault(node, [])
        return node

    def add(self, line: str) -> int:
        """Parse one line and return the number of the template it joins."""
        for node in self.lit:
            self.tree.mark_node(node, "idle")
        self.lit = []
        tokens = line.split()
        self.show_row(LINE, tokens)
        for k in range(len(tokens)):
            self.mark_cell(LINE, k, "active" if k < self.depth else "idle")
        leaf = self.route(tokens)
        if not self.groups[leaf]:
            self.show_row(TEMPLATE, [])
            self.show_template(-1)
            self.t.set("similarity", "no template in this leaf yet")
        best, best_same, best_wildcards = -1, -1, -1
        for number in self.groups[leaf]:
            template = self.templates[number]
            self.show_row(TEMPLATE, template)
            self.show_template(number)
            for k in range(len(template)):
                if template[k] == WILDCARD:
                    self.mark_cell(TEMPLATE, k, "frontier")
                else:
                    self.mark_cell(TEMPLATE, k, "done" if template[k] == tokens[k] else "rejected")
            same, wildcards = similarity(template, tokens)
            self.t.set("similarity", f"T{number + 1}: {same}/{len(tokens)} = {same * 100 // len(tokens)}%")
            if same > best_same or (same == best_same and wildcards > best_wildcards):
                best, best_same, best_wildcards = number, same, wildcards
        if best >= 0 and best_same * 100 >= self.threshold * len(tokens):
            self.counts[best] += 1
            template = self.templates[best]
            changed = False
            for k in range(len(template)):
                if template[k] != WILDCARD and template[k] != tokens[k]:
                    template[k] = WILDCARD
                    changed = True
            if changed:
                self.show_row(TEMPLATE, template)
                for k in range(len(template)):
                    if template[k] == WILDCARD:
                        self.mark_cell(TEMPLATE, k, "frontier")
                self.t.note(f"T{best + 1} absorbs the line: the positions that differ become {WILDCARD}")
        else:
            if best >= 0 and not self.split_noted:
                self.split_noted = True
                self.t.note(f"No template in this leaf reaches {self.threshold}%: the line starts a new one")
            best = len(self.templates)
            self.templates.append(list(tokens))
            self.counts.append(1)
            self.groups[leaf].append(best)
            node = self.tree.add_node(f"T{best + 1}")
            self.tree.add_edge(leaf, node)
            self.template_node.append(node)
        self.show_template(best)
        self.tree.set_value(self.template_node[best], self.counts[best])
        self.light(self.template_node[best])
        return best


def mine(lines: list[str], depth: int, threshold: int, t: Tracer) -> list[int]:
    """Parse every line; return the template each line joined."""
    width = max(len(line.split()) for line in lines)
    miner = Miner(depth, threshold, width, t)
    t.set("threshold", f"{threshold}%")
    joined = []
    for k, line in enumerate(lines):
        t.set("line", f"{k + 1} of {len(lines)}: {' '.join(line.split())}")
        joined.append(miner.add(line))
    listing = t.symbol_list("templates")
    for k, template in enumerate(miner.templates):
        listing.append(f"T{k + 1} ({miner.counts[k]}): {' '.join(template)}")
    t.note(f"{len(lines)} lines, {len(miner.templates)} templates at a threshold of {threshold}%")
    return joined


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Route")
    t.legend("done", "Agrees")
    t.legend("rejected", "Differs")
    t.legend("frontier", "Wildcard")
    mine(input["lines"], input["depth"], input["threshold"], t)
