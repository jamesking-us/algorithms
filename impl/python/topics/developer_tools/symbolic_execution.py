"""Symbolic execution: run a function on unknown inputs, fork at every branch that depends on them,
carry the condition each path needs, drop paths whose condition nothing satisfies, and solve the
condition of a path that reaches a failure to get an input that triggers it."""

from algoviz import TracedGrid, TracedNode, Tracer

NEGATED = {"<": ">=", ">=": "<", ">": "<=", "<=": ">", "==": "!=", "!=": "=="}


def holds(left: int, comparison: str, right: int) -> bool:
    if comparison == "<":
        return left < right
    if comparison == "<=":
        return left <= right
    if comparison == ">":
        return left > right
    if comparison == ">=":
        return left >= right
    if comparison == "==":
        return left == right
    if comparison == "!=":
        return left != right
    raise ValueError(f"unknown comparison {comparison}")


class Statement:
    """One statement of the function, and the row of the table of code it is shown in.

    `kind` is "def" (target = expr), "if" (condition, then, otherwise), "while" (condition, then) or
    "fail". An expression is one operand or `operand op operand` with op one of + - *; a condition
    is `operand comparison operand`.
    """

    def __init__(self, kind: str, row: int) -> None:
        self.kind = kind
        self.row = row
        self.target = ""
        self.tokens: list[str] = []
        self.then: list[Statement] = []
        self.otherwise: list[Statement] = []


def parse(source: list[dict], depth: int, labels: list[str]) -> list[Statement]:
    """Turn the statements of the input into Statement objects, adding a line of code for each. A
    line starts with one dot for each block it is nested in."""
    indent = "· " * depth
    out: list[Statement] = []
    for item in source:
        if "def" in item:
            statement = Statement("def", len(labels))
            statement.target = item["def"]
            statement.tokens = item["expr"]
            labels.append(f"{indent}{item['def']} = {' '.join(item['expr'])}")
        elif "if" in item:
            statement = Statement("if", len(labels))
            statement.tokens = item["if"]
            labels.append(f"{indent}if {' '.join(item['if'])}:")
            statement.then = parse(item["then"], depth + 1, labels)
            if item.get("else"):
                labels.append(f"{indent}else:")
                statement.otherwise = parse(item["else"], depth + 1, labels)
        elif "while" in item:
            statement = Statement("while", len(labels))
            statement.tokens = item["while"]
            labels.append(f"{indent}while {' '.join(item['while'])}:")
            statement.then = parse(item["do"], depth + 1, labels)
        else:
            statement = Statement("fail", len(labels))
            labels.append(f"{indent}fail()")
        out.append(statement)
    return out


class Constraint:
    """`left comparison right`, where each side is a linear expression over the inputs: a coefficient
    for each input and then a constant."""

    def __init__(self, left: list[int], comparison: str, right: list[int]) -> None:
        self.left = left
        self.comparison = comparison
        self.right = right


class Explorer:
    """The function, its inputs, and what the exploration has found so far.

    A symbolic value is a list: the coefficient of each input, then a constant. With inputs x and y,
    [2, -1, 3] is 2*x - y + 3 and [0, 0, 7] is the number 7.
    """

    def __init__(self, input: dict, t: Tracer) -> None:
        self.t = t
        self.inputs: list[str] = input["inputs"]
        if not 1 <= len(self.inputs) <= 2:
            raise ValueError("one or two inputs")
        self.lo, self.hi = input["domain"]
        self.unroll: int = input["unroll"]
        labels = [f"f({', '.join(self.inputs)}):"]
        self.body = parse(input["body"], 0, labels)
        self.code: TracedGrid = t.table("code", labels, ["runs"])
        self.executed = [0] * len(labels)
        self.tree = t.nodes("paths", "tree")
        self.condition = t.symbol_stack("path condition")
        self.constraints: list[Constraint] = []
        self.names: list[str] = []  # the variables assigned so far on this path, and their values
        self.values: list[list[int]] = []
        self.paths = 0
        self.solver_calls = 0
        self.failures: list[list[int]] = []  # an input for each path that reaches fail()
        self.outcomes: list[tuple[str, list[Constraint]]] = []  # how each path ended, and its condition

    # -- symbolic values -----------------------------------------------------------

    def constant(self, value: int) -> list[int]:
        return [0] * len(self.inputs) + [value]

    def is_constant(self, value: list[int]) -> bool:
        return all(c == 0 for c in value[:-1])

    def operand(self, token: str) -> list[int]:
        if token in self.inputs:
            value = self.constant(0)
            value[self.inputs.index(token)] = 1
            return value
        if token in self.names:
            return self.values[self.names.index(token)]
        if "a" <= token[0] <= "z":
            raise ValueError(f"{token} is read before it is written")
        return self.constant(int(token))

    def evaluate(self, tokens: list[str]) -> list[int]:
        """The symbolic value of `operand` or `operand op operand`."""
        left = self.operand(tokens[0])
        if len(tokens) == 1:
            return left
        right = self.operand(tokens[2])
        if tokens[1] == "+":
            return [a + b for a, b in zip(left, right)]
        if tokens[1] == "-":
            return [a - b for a, b in zip(left, right)]
        if tokens[1] == "*":
            if self.is_constant(left):
                return [left[-1] * b for b in right]
            if self.is_constant(right):
                return [a * right[-1] for a in left]
            raise ValueError("a product of two unknowns is not linear")
        raise ValueError(f"unknown operator {tokens[1]}")

    def text(self, value: list[int]) -> str:
        """A linear expression as text, such as `x + 3` or `2*x - y`."""
        out = ""
        for k in range(len(self.inputs)):
            c = value[k]
            if c == 0:
                continue
            term = self.inputs[k] if abs(c) == 1 else f"{abs(c)}*{self.inputs[k]}"
            if out == "":
                out = term if c > 0 else f"-{term}"
            else:
                out += f" + {term}" if c > 0 else f" - {term}"
        c = value[-1]
        if out == "":
            return str(c)
        if c > 0:
            out += f" + {c}"
        elif c < 0:
            out += f" - {-c}"
        return out

    def describe(self, constraint: Constraint) -> str:
        return f"{self.text(constraint.left)} {constraint.comparison} {self.text(constraint.right)}"

    # -- the solver ----------------------------------------------------------------

    def satisfied(self, constraints: list[Constraint], point: list[int]) -> bool:
        for constraint in constraints:
            left = constraint.left[-1]
            right = constraint.right[-1]
            for k in range(len(point)):
                left += constraint.left[k] * point[k]
                right += constraint.right[k] * point[k]
            if not holds(left, constraint.comparison, right):
                return False
        return True

    def solve(self, constraints: list[Constraint], count_all: bool) -> tuple[list[int] | None, int]:
        """Try every combination of input values in the domain, smallest first. Returns the first one
        that satisfies all the constraints (or None) and, if `count_all`, how many do."""
        self.solver_calls += 1
        first = None
        count = 0
        point = [self.lo] * len(self.inputs)
        while True:
            if self.satisfied(constraints, point):
                count += 1
                if first is None:
                    first = list(point)
                if not count_all:
                    break
            k = len(point) - 1
            while k >= 0 and point[k] == self.hi:
                point[k] = self.lo
                k -= 1
            if k < 0:
                break
            point[k] += 1
        return first, count

    # -- exploration ---------------------------------------------------------------

    def finish(self, node: TracedNode, outcome: str, state: str) -> None:
        """A path has ended at this node of the tree."""
        self.paths += 1
        self.t.set("paths", self.paths)
        self.outcomes.append((outcome, list(self.constraints)))
        node.note(outcome)
        node.mark(state)

    def branch(self, node: TracedNode, field: str, label: str, constraint: Constraint) -> TracedNode | None:
        """Add a constraint to the path condition and a child to the tree. If nothing in the domain
        satisfies the condition any more, the path is dropped and None is returned."""
        child = self.tree.create(0, label)
        node.set_child(field, child)
        self.constraints.append(constraint)
        self.condition.push(self.describe(constraint))
        model, _ = self.solve(self.constraints, False)
        self.t.set("solver calls", self.solver_calls)
        if model is None:
            child.note("unsat")
            child.mark("rejected")
            self.leave()
            return None
        return child

    def leave(self) -> None:
        """Back out of the branch taken last."""
        self.constraints.pop()
        self.condition.pop()

    def explore(self, work: list[tuple[list[Statement], int]], node: TracedNode, unrolled: int) -> None:
        """Run the statements still to do on this path. `work` is a stack of (statements, index of
        the next one); `unrolled` counts the loop iterations taken so far on this path."""
        while work:
            statements, k = work[-1]
            if k == len(statements):
                work.pop()
                continue
            work[-1] = (statements, k + 1)
            statement = statements[k]
            self.executed[statement.row] += 1
            self.code.set(statement.row, 0, self.executed[statement.row])
            if statement.kind == "def":
                value = self.evaluate(statement.tokens)
                if statement.target in self.names:
                    self.values[self.names.index(statement.target)] = value
                else:
                    self.names.append(statement.target)
                    self.values.append(value)
                self.t.set(statement.target, self.text(value))
                continue
            if statement.kind == "fail":
                model, count = self.solve(self.constraints, True)
                self.t.set("solver calls", self.solver_calls)
                self.failures.append(model)
                self.finish(node, "BUG", "target")
                total = (self.hi - self.lo + 1) ** len(self.inputs)
                found = ", ".join(f"{self.inputs[i]} = {model[i]}" for i in range(len(model)))
                self.t.note(f"fail() is reached. Solving the path condition gives {found}; {count} of the "
                            f"{total} possible inputs take this path")
                return
            left = self.evaluate([statement.tokens[0]])
            right = self.evaluate([statement.tokens[2]])
            comparison = statement.tokens[1]
            loop = statement.kind == "while"
            if self.is_constant(left) and self.is_constant(right):
                # Nothing unknown in the condition: only one way to go, and no fork.
                if holds(left[-1], comparison, right[-1]):
                    if loop:
                        if unrolled == self.unroll:
                            self.finish(node, "cut", "frontier")
                            return
                        unrolled += 1
                        work[-1] = (statements, k)  # after the body, test the condition again
                    work.append((statement.then, 0))
                elif not loop:
                    work.append((statement.otherwise, 0))
                continue
            names, values = list(self.names), list(self.values)
            below = work[:-1]
            source = f"{statement.tokens[0]}{comparison}{statement.tokens[2]}"
            child = self.branch(node, "0", source, Constraint(left, comparison, right))
            if child is not None:
                if loop and unrolled == self.unroll:
                    self.finish(child, "cut", "frontier")
                elif loop:
                    self.explore(below + [(statements, k), (statement.then, 0)], child, unrolled + 1)
                else:
                    self.explore(below + [(statements, k + 1), (statement.then, 0)], child, unrolled)
                self.leave()
            for i in range(len(self.names)):  # the other branch starts from the values at the fork
                if i >= len(names):
                    self.t.set(self.names[i], None)
                elif self.values[i] != values[i]:
                    self.t.set(names[i], self.text(values[i]))
            self.names, self.values = names, values
            source = f"{statement.tokens[0]}{NEGATED[comparison]}{statement.tokens[2]}"
            child = self.branch(node, "1", source, Constraint(left, NEGATED[comparison], right))
            if child is not None:
                self.explore(below + [(statements, k + 1), (statement.otherwise, 0)], child, unrolled)
                self.leave()
            return
        self.finish(node, "ok", "done")

    def run(self) -> None:
        root = self.tree.create(0, "start")
        self.explore([(self.body, 0)], root, 0)


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Ends normally")
    t.legend("target", "Reaches fail()")
    t.legend("rejected", "No input takes this path")
    t.legend("frontier", "Cut off: loop limit reached")
    explorer = Explorer(input, t)
    explorer.run()
    cut = sum(1 for outcome, _ in explorer.outcomes if outcome == "cut")
    summary = (f"{explorer.paths} paths explored with {explorer.solver_calls} solver calls; "
               f"{len(explorer.failures)} reach fail()")
    if cut > 0:
        summary += f"; {cut} cut off after {explorer.unroll} loop iterations, so longer runs were not examined"
    t.note(summary)
