"""Shunting-yard: turn an infix expression into postfix with a stack of operators, then evaluate the postfix with a stack of values."""

from algoviz import TracedNode, TracedText, Tracer

# How tightly each operator binds. "(" binds least of all, so nothing is ever popped past it.
PRECEDENCE = {"(": 0, "+": 1, "-": 1, "*": 2, "^": 3}
RIGHT_ASSOCIATIVE = "^"  # 2^3^2 is 2^(3^2); the others group to the left: 8-3-2 is (8-3)-2


class OperatorStack:
    """A linked stack of operators. Each node shows its operator and holds its precedence."""

    def __init__(self, t: Tracer) -> None:
        self.nodes = t.nodes("operators", "list")
        self.top: TracedNode | None = None
        self.symbols: list[str] = []  # the operators from bottom to top, untraced
        self.positions: list[int] = []  # and where each stands in the expression

    def empty(self) -> bool:
        return self.top is None

    def push(self, symbol: str, position: int) -> None:
        node = self.nodes.create(PRECEDENCE[symbol], symbol)
        if self.top is not None:
            node.next = self.top
        self.top = node
        self.nodes.pointer("top", node)
        self.symbols.append(symbol)
        self.positions.append(position)

    def pop(self) -> tuple[str, int]:
        """Take the top operator off: its symbol and where it stands in the expression."""
        node = self.top
        self.top = node.next
        self.nodes.pointer("top", self.top)
        self.nodes.free(node)
        return self.symbols.pop(), self.positions.pop()

    def top_precedence(self) -> int:
        return self.top.value


def to_postfix(expression: TracedText, t: Tracer) -> TracedText:
    """Read the infix expression once, left to right. Numbers go straight to the output; operators wait on the stack.

    An operator waits until one that binds less tightly arrives, so everything popped before
    it binds at least as tightly and belongs in the output first.
    """
    output = t.text("output", "")
    output.align(expression, 0)
    operators = OperatorStack(t)

    def pop_to_output() -> None:
        symbol, position = operators.pop()
        output.append(symbol)
        expression.mark(position, "done")

    for i in range(expression.size()):
        expression.pointer("i", i)
        token = expression.get(i)
        if token.isdigit():
            output.append(token)
            expression.mark(i, "done")
        elif token == "(":
            operators.push(token, i)
            expression.mark(i, "frontier")
        elif token == ")":
            while operators.top_precedence() != PRECEDENCE["("]:
                pop_to_output()
            _, opening = operators.pop()  # parentheses never reach the output
            expression.mark(opening, "rejected")
            expression.mark(i, "rejected")
        else:
            mine = PRECEDENCE[token]
            while not operators.empty():
                above = operators.top_precedence()
                if above < mine or (above == mine and token == RIGHT_ASSOCIATIVE):
                    break
                pop_to_output()
            operators.push(token, i)
            expression.mark(i, "frontier")
    expression.pointer("i", -1)
    while not operators.empty():
        pop_to_output()
    return output


def apply(operator: str, a: int, b: int) -> int:
    if operator == "+":
        return a + b
    if operator == "-":
        return a - b
    if operator == "*":
        return a * b
    power = 1  # "^": b is never negative
    for _ in range(b):
        power *= a
    return power


def evaluate(postfix: TracedText, t: Tracer) -> int:
    """Evaluate postfix with a stack of values: a number is pushed; an operator pops two and pushes the result."""
    values = t.stack("values")
    for i in range(postfix.size()):
        postfix.pointer("i", i)
        token = postfix.get(i)
        if token.isdigit():
            values.push(ord(token) - ord("0"))
        else:
            b = values.pop()  # the right operand is on top
            a = values.pop()
            values.push(apply(token, a, b))
    postfix.pointer("i", -1)
    return values.pop()


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "On the stack")
    t.legend("done", "In the output")
    t.legend("rejected", "Dropped")
    expression = t.text("expression", input["expression"])
    t.note("Precedence: ^ binds tightest, then *, then + and -. Equal operators group to the left, except ^")
    postfix = to_postfix(expression, t)
    t.note("The postfix needs no parentheses and no precedence: evaluate it left to right with a stack of values")
    result = evaluate(postfix, t)
    t.set("result", result)
