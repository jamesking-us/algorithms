"""Pratt parsing: one loop parses every operator. Each operator has a left and a right binding
power; the loop keeps extending the expression on its left while the next operator binds at
least as tightly as the caller asked for. The tree is then compiled to the bytecode of a stack
machine, which runs it.

Expressions hold whole numbers, + - * ^, prefix minus, parentheses and calls of max, min and abs.
"""

from algoviz import TracedGrid, TracedNode, TracedNodes, TracedText, Tracer

LEFT, RIGHT = 0, 1  # the columns of the binding power table
ROWS = ["+ -", "*", "^", "prefix -", "call ("]
ADD, MUL, POW, PREFIX, CALL = range(5)
POWERS = [(10, 11), (20, 21), (31, 30), (0, 25), (40, 0)]  # ^ binds right to left: its right power is lower
OPCODES = {"+": "add", "-": "sub", "*": "mul", "^": "pow"}


def tokenize(source: str) -> list[tuple[str, int, int]]:
    """The tokens of the source, each with where it starts and ends (inclusive)."""
    tokens: list[tuple[str, int, int]] = []
    i = 0
    while i < len(source):
        start = i
        if source[i] == " ":
            i += 1
            continue
        if source[i].isdigit():
            while i < len(source) and source[i].isdigit():
                i += 1
        elif source[i].isalpha():
            while i < len(source) and source[i].isalpha():
                i += 1
        else:
            i += 1
        tokens.append((source[start:i], start, i - 1))
    return tokens


class Parser:
    """Parses the tokens into a tree of nodes, reading binding powers from the table."""

    def __init__(self, text: TracedText, powers: TracedGrid, t: Tracer) -> None:
        self.text = text
        self.powers = powers
        self.t = t
        self.tokens = tokenize(text.to_string())
        self.next = 0
        self.tree: TracedNodes = t.nodes("tree", "tree")
        self.kinds: dict[int, str] = {}  # what each node of the tree stands for, by node id
        self.labels: dict[int, str] = {}  # and the text it shows

    def peek(self) -> str:
        return self.tokens[self.next][0] if self.next < len(self.tokens) else ""

    def take(self) -> str:
        """Consume the next token and show it consumed."""
        token, start, end = self.tokens[self.next]
        self.next += 1
        self.text.range("token", start, end)
        for i in range(start, end + 1):
            self.text.mark(i, "done")
        return token

    def expect(self, token: str) -> None:
        if self.peek() != token:
            raise ValueError(f"expected {token!r} at token {self.next}")
        self.take()

    def node(self, kind: str, label: str, value: int, children: list[TracedNode]) -> TracedNode:
        made = self.tree.create(value, label)
        self.kinds[made.id] = kind
        self.labels[made.id] = label
        if children:
            made.set_children(children)
        return made

    def expression(self, min_power: int) -> TracedNode:
        """Parse an expression whose operators all bind at least `min_power` tightly to their left."""
        self.t.enter("expression", min_power=min_power)
        token = self.take()
        # The token that starts an expression: a number, a name, a prefix minus or an opening parenthesis.
        if token.isdigit():
            left = self.node("number", token, int(token), [])
        elif token.isalpha():
            left = self.node("name", token, 0, [])
        elif token == "-":
            power = self.powers.get(PREFIX, RIGHT)
            negation = self.node("neg", "neg", 0, [])
            operand = self.expression(power)
            negation.set_children([operand])
            left = negation
        elif token == "(":
            left = self.expression(0)
            self.expect(")")
        else:
            raise ValueError(f"unexpected {token!r}")
        # Operators that follow: each takes what is on its left if it binds tightly enough.
        while self.peek() in ("+", "-", "*", "^", "("):
            operator = self.peek()
            row = CALL if operator == "(" else (ADD if operator in "+-" else (MUL if operator == "*" else POW))
            power = self.powers.get(row, LEFT)
            if power < min_power:
                # The operator waiting in the caller binds more tightly: it takes `left`.
                self.t.note(f"{operator} binds with {power} < {min_power}: return, and the operator before takes the operand")
                break
            self.take()
            if operator == "(":
                call = self.node("call", self.labels[left.id] + "()", 0, [left])
                arguments = [left]
                if self.peek() != ")":
                    arguments.append(self.expression(0))
                    call.set_children(list(arguments))
                    while self.peek() == ",":
                        self.take()
                        arguments.append(self.expression(0))
                        call.set_children(list(arguments))
                self.expect(")")
                left = call
            else:
                right_power = self.powers.get(row, RIGHT)
                binary = self.node("binary", operator, 0, [left])
                right = self.expression(right_power)
                binary.set_children([left, right])
                left = binary
        self.t.exit()
        return left

    def parse(self) -> TracedNode:
        root = self.expression(0)
        if self.next < len(self.tokens):
            raise ValueError(f"unexpected {self.peek()!r} after the expression")
        self.text.range("token", 1, 0)
        return root


def compile_tree(node: TracedNode, parser: Parser, code: TracedGrid, program: list[tuple[str, int]]) -> None:
    """Post-order: the code of the operands, then the instruction that combines them."""
    kind = parser.kinds[node.id]
    children = node.children()
    if kind == "number":
        emit(code, program, "push", node.peek())
    elif kind == "neg":
        compile_tree(children[0], parser, code, program)
        emit(code, program, "neg", 0)
    elif kind == "binary":
        compile_tree(children[0], parser, code, program)
        compile_tree(children[1], parser, code, program)
        emit(code, program, OPCODES[parser.labels[node.id]], 0)
    elif kind == "call":
        for argument in children[1:]:
            compile_tree(argument, parser, code, program)
        children[0].mark("path")  # the name of the function, compiled into the call instruction
        emit(code, program, parser.labels[children[0].id], len(children) - 1)
    else:
        raise ValueError(f"{parser.labels[node.id]} is not called")
    node.mark("path")


def emit(code: TracedGrid, program: list[tuple[str, int]], op: str, argument: int) -> None:
    """Append an instruction: its operation and, for push and calls, its argument."""
    row = code.add_row(str(len(program)))
    code.set_text(row, 0, op)
    if op == "push" or op in ("max", "min", "abs"):
        code.set(row, 1, argument)
    program.append((op, argument))


def power(base: int, exponent: int) -> int:
    result = 1
    for _ in range(exponent):
        result *= base
    return result


def execute(code: TracedGrid, program: list[tuple[str, int]], t: Tracer) -> int:
    """Run the bytecode: every instruction takes its operands off the stack and pushes its result."""
    stack = t.stack("stack")
    for pc in range(len(program)):
        if pc > 0:
            code.mark(pc - 1, 0, "done")
        code.mark(pc, 0, "active")
        op, argument = program[pc]
        if op == "push":
            stack.push(argument)
        elif op == "neg":
            stack.push(-stack.pop())
        elif op in ("max", "min", "abs"):
            best = stack.pop()
            for _ in range(argument - 1):
                value = stack.pop()
                if (op == "max" and value > best) or (op == "min" and value < best):
                    best = value
            if op == "abs" and best < 0:
                best = -best
            stack.push(best)
        else:
            b = stack.pop()  # the right operand is on top
            a = stack.pop()
            if op == "add":
                stack.push(a + b)
            elif op == "sub":
                stack.push(a - b)
            elif op == "mul":
                stack.push(a * b)
            else:
                stack.push(power(a, b))
    code.mark(len(program) - 1, 0, "done")
    return stack.pop()


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Read")
    t.legend("path", "Compiled")
    powers = t.table("binding powers", ROWS, ["left", "right"])
    for row in range(len(ROWS)):
        left, right = POWERS[row]
        if row == PREFIX:
            powers.set_text(row, LEFT, "-")
        else:
            powers.set(row, LEFT, left)
        if row == CALL:
            powers.set_text(row, RIGHT, "-")
        else:
            powers.set(row, RIGHT, right)
    text = t.text("source", input["expression"])
    parser = Parser(text, powers, t)
    root = parser.parse()
    t.note("Compile the tree in post-order: operands first, then the operation that uses them")
    code = t.table("bytecode", [], ["op", "arg"])
    program: list[tuple[str, int]] = []
    compile_tree(root, parser, code, program)
    result = execute(code, program, t)
    t.set("result", result)
