"""Taint tracking: mark what untrusted sources return, carry the mark through assignments, joins and
calls without running the program, and report every path by which it reaches a call that acts. One
real run of the program then shows which of the reported flows actually happen."""

from algoviz import TracedGrid, Tracer


class Operand:
    """A variable (its column in the table), a number, or a piece of text."""

    def __init__(self, variable: int, number: int | None) -> None:
        self.variable = variable  # -1 for a literal
        self.number = number  # None for a variable or for text


class Statement:
    """One statement and its row in the table of code.

    `kind` is "def" (target = operand, or target = operand + operand), "call" (a call, with or
    without a target) or "if" (`operand comparison operand`, then, otherwise).
    """

    def __init__(self, kind: str, row: int) -> None:
        self.kind = kind
        self.row = row
        self.target = -1
        self.callee = ""
        self.operands: list[Operand] = []
        self.comparison = ""
        self.then: list[Statement] = []
        self.otherwise: list[Statement] = []


class Function:
    """A helper function: parameters, body and the variable it returns."""

    def __init__(self, name: str) -> None:
        self.name = name
        self.params: list[int] = []
        self.locals: list[int] = []
        self.body: list[Statement] = []
        self.result = -1
        self.header_row = -1
        self.return_row = -1


class Program:
    """A main body and helper functions, turned into statements, lines of code and variables."""

    def __init__(self, input: dict) -> None:
        self.sources: list[str] = input["sources"]
        self.sanitisers: list[str] = input["sanitisers"]
        self.sinks: list[str] = input["sinks"]
        self.labels: list[str] = []  # the lines of code
        self.variables: list[str] = []  # the columns: every variable of the main body, then of each function
        self.scope: list[int] = []  # which function each variable belongs to, -1 for the main body
        self.source_rows: list[int] = []  # the lines that call a source; taint label k comes from source_rows[k]
        self.functions: list[Function] = [Function(f["name"]) for f in input.get("functions", [])]
        self.body = self.parse(input["body"], -1, 0)
        for k, spec in enumerate(input.get("functions", [])):
            function = self.functions[k]
            function.header_row = len(self.labels)
            self.labels.append(f"def {function.name}({', '.join(spec['params'])}):")
            function.params = [self.variable(name, k) for name in spec["params"]]
            function.body = self.parse(spec["body"], k, 1)
            function.result = self.variable(spec["result"], k)
            function.return_row = len(self.labels)
            self.labels.append(f"  return {spec['result']}")
            function.locals = [v for v in range(len(self.variables)) if self.scope[v] == k]
        self.labels = [f"{row + 1}: {label}" for row, label in enumerate(self.labels)]

    def variable(self, name: str, scope: int) -> int:
        """The column of a variable, adding one the first time the name is met in its scope."""
        for v in range(len(self.variables)):
            if self.variables[v] == name and self.scope[v] == scope:
                return v
        self.variables.append(name)
        self.scope.append(scope)
        return len(self.variables) - 1

    def operand(self, token: str, scope: int) -> Operand:
        if "a" <= token[0] <= "z":
            return Operand(self.variable(token, scope), None)
        if token[0] == "-" or "0" <= token[0] <= "9":
            return Operand(-1, int(token))
        return Operand(-1, None)

    def function(self, name: str) -> Function | None:
        for function in self.functions:
            if function.name == name:
                return function
        return None

    def parse(self, source: list[dict], scope: int, depth: int) -> list[Statement]:
        indent = "  " * depth
        out: list[Statement] = []
        for item in source:
            row = len(self.labels)
            if "if" in item:
                statement = Statement("if", row)
                left, comparison, right = item["if"]
                statement.operands = [self.operand(left, scope), self.operand(right, scope)]
                statement.comparison = comparison
                self.labels.append(f"{indent}if {left} {comparison} {right}:")
                statement.then = self.parse(item["then"], scope, depth + 1)
                if item.get("else"):
                    self.labels.append(f"{indent}else:")
                    statement.otherwise = self.parse(item["else"], scope, depth + 1)
            elif "call" in item:
                statement = Statement("call", row)
                statement.callee = item["call"]
                statement.operands = [self.operand(token, scope) for token in item["args"]]
                text = f"{item['call']}({', '.join(item['args'])})"
                if "def" in item:
                    text = f"{item['def']} = {text}"
                if item["call"] in self.sources:
                    self.source_rows.append(row)
                self.labels.append(indent + text)
                if "def" in item:
                    statement.target = self.variable(item["def"], scope)
            else:
                statement = Statement("def", row)
                tokens = item["expr"]
                statement.operands = [self.operand(tokens[k], scope) for k in range(0, len(tokens), 2)]
                self.labels.append(f"{indent}{item['def']} = {' '.join(tokens)}")
                statement.target = self.variable(item["def"], scope)
            out.append(statement)
        return out


class StaticAnalysis:
    """Follow taint through the program text. Both arms of every `if` are followed, and what
    either leaves tainted stays tainted after it.

    `state[v][k]` says how taint label k reached variable v: the number of the last step of its
    route, or -1 if it has not. A step is a cell of the table, and the step before it.
    """

    def __init__(self, program: Program, table: TracedGrid, flows: TracedGrid, t: Tracer) -> None:
        self.program = program
        self.table = table
        self.flows = flows
        self.t = t
        self.count = len(program.source_rows)
        self.step_row: list[int] = []
        self.step_column: list[int] = []
        self.step_before: list[int] = []
        self.state = [[-1] * self.count for _ in program.variables]
        self.found: list[tuple[int, int]] = []  # the flows reported: (label, row of the sink)
        self.calling: list[str] = []

    def step(self, row: int, column: int, before: int) -> int:
        self.step_row.append(row)
        self.step_column.append(column)
        self.step_before.append(before)
        return len(self.step_row) - 1

    def show(self, row: int, v: int) -> None:
        """Write which sources taint variable v into its cell on a line."""
        numbers = [str(k + 1) for k in range(self.count) if self.state[v][k] != -1]
        if numbers:
            self.table.set_text(row, v, "S" + ",".join(numbers))
            self.table.mark(row, v, "target")
        else:
            self.table.set_text(row, v, "ok")
            self.table.mark(row, v, "done")

    def assign(self, row: int, target: int, operands: list[Operand]) -> None:
        """The target carries every label that some operand carries."""
        merged = [-1] * self.count
        for operand in operands:
            if operand.variable != -1:
                for k in range(self.count):
                    if merged[k] == -1 and self.state[operand.variable][k] != -1:
                        merged[k] = self.step(row, target, self.state[operand.variable][k])
        self.state[target] = merged
        self.show(row, target)

    def report(self, statement: Statement) -> None:
        """A sink is called: each label on an argument is a flow from its source to here."""
        program = self.program
        for operand in statement.operands:
            if operand.variable == -1:
                continue
            self.show(statement.row, operand.variable)
            for k in range(self.count):
                last = self.state[operand.variable][k]
                if last == -1 or (k, statement.row) in self.found:
                    continue
                self.found.append((k, statement.row))
                rows: list[int] = []
                while last != -1:
                    self.table.mark(self.step_row[last], self.step_column[last], "path")
                    rows.append(self.step_row[last])
                    last = self.step_before[last]
                rows.reverse()
                route = " > ".join(str(row + 1) for row in rows + [statement.row])
                row = self.flows.add_row(f"S{k + 1} to {statement.callee}(): lines {route}")
                self.flows.set(row, 0, len(rows))
                self.t.note(f"Flow: what the source on line {program.source_rows[k] + 1} returned can reach "
                            f"{statement.callee}() on line {statement.row + 1}")

    def call(self, statement: Statement) -> None:
        program = self.program
        row = statement.row
        if statement.callee in program.sources:
            if statement.target != -1:
                k = program.source_rows.index(row)
                self.state[statement.target] = [-1] * self.count
                self.state[statement.target][k] = self.step(row, statement.target, -1)
                self.show(row, statement.target)
            return
        if statement.callee in program.sinks:
            self.report(statement)
        function = program.function(statement.callee)
        if function is not None:
            if function.name in self.calling:
                raise ValueError("recursion is not supported")
            self.calling.append(function.name)
            arriving = []
            for operand in statement.operands:  # read every argument before any parameter is written
                arriving.append([-1] * self.count if operand.variable == -1 else self.state[operand.variable])
            for v in function.locals:
                self.state[v] = [-1] * self.count
            for k in range(len(function.params)):
                self.state[function.params[k]] = [
                    -1 if before == -1 else self.step(function.header_row, function.params[k], before)
                    for before in arriving[k]]
                self.show(function.header_row, function.params[k])
            self.block(function.body)
            self.show(function.return_row, function.result)
            self.calling.pop()
            if statement.target != -1:
                self.assign(row, statement.target, [Operand(function.result, None)])
            return
        if statement.target == -1:
            return
        if statement.callee in program.sanitisers or statement.callee in program.sinks:
            self.state[statement.target] = [-1] * self.count  # whatever went in, the result is clean
            self.show(row, statement.target)
        else:
            self.assign(row, statement.target, statement.operands)  # an unknown function: assume the worst

    def block(self, statements: list[Statement]) -> None:
        for statement in statements:
            if statement.kind == "def":
                self.assign(statement.row, statement.target, statement.operands)
            elif statement.kind == "call":
                self.call(statement)
            else:
                before = [list(labels) for labels in self.state]
                self.block(statement.then)
                after_then = self.state
                self.state = before
                self.block(statement.otherwise)
                for v in range(len(self.state)):  # tainted after the `if` when tainted at the end of either arm
                    for k in range(self.count):
                        if after_then[v][k] != -1:
                            self.state[v][k] = after_then[v][k]


class Run:
    """Execute the program once, with a set of taint labels beside every value.

    A value is a number, or None for text, whose content is not modelled.
    """

    def __init__(self, program: Program, table: TracedGrid) -> None:
        self.program = program
        self.table = table
        self.ran = len(program.variables)  # the column that shows which lines ran
        self.value: list[int | None] = [None] * len(program.variables)
        self.taint = [0] * len(program.variables)  # bit k is set when label k is on the value
        self.happened: list[tuple[int, int]] = []  # (label, row of the sink) for every tainted sink call
        self.depth = 0

    def read(self, operand: Operand) -> tuple[int | None, int]:
        if operand.variable == -1:
            return operand.number, 0
        return self.value[operand.variable], self.taint[operand.variable]

    def compare(self, statement: Statement) -> bool:
        left, _ = self.read(statement.operands[0])
        right, _ = self.read(statement.operands[1])
        if left is None or right is None:
            raise ValueError("a condition must compare numbers")
        if statement.comparison == "==":
            return left == right
        if statement.comparison == "!=":
            return left != right
        if statement.comparison == "<":
            return left < right
        if statement.comparison == ">":
            return left > right
        raise ValueError(f"unknown comparison {statement.comparison}")

    def block(self, statements: list[Statement]) -> None:
        program = self.program
        for statement in statements:
            self.table.set_text(statement.row, self.ran, "✓")
            if statement.kind == "if":
                self.block(statement.then if self.compare(statement) else statement.otherwise)
                continue
            value: int | None = None
            taint = 0
            for k, operand in enumerate(statement.operands):
                number, labels = self.read(operand)
                taint |= labels
                if statement.kind == "def":  # a sum of numbers is a number; anything else is text
                    value = number if k == 0 else (None if value is None or number is None else value + number)
            if statement.kind == "call":
                function = program.function(statement.callee)
                if statement.callee in program.sources:
                    taint = 1 << program.source_rows.index(statement.row)
                elif statement.callee in program.sinks:
                    for k in range(len(program.source_rows)):
                        if taint >> k & 1 and (k, statement.row) not in self.happened:
                            self.happened.append((k, statement.row))
                    taint = 0
                elif statement.callee in program.sanitisers:
                    taint = 0
                elif function is not None:
                    self.depth += 1
                    if self.depth > 20:
                        raise ValueError("recursion is not supported")
                    arguments = [self.read(operand) for operand in statement.operands]
                    for k in range(len(function.params)):
                        self.value[function.params[k]], self.taint[function.params[k]] = arguments[k]
                    self.table.set_text(function.header_row, self.ran, "✓")
                    self.block(function.body)
                    self.table.set_text(function.return_row, self.ran, "✓")
                    value, taint = self.value[function.result], self.taint[function.result]
                    self.depth -= 1
            if statement.target != -1:
                self.value[statement.target] = value
                self.taint[statement.target] = taint


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Tainted")
    t.legend("done", "Clean")
    t.legend("path", "On a reported flow")
    t.legend("visited", "Did not happen in the run")
    program = Program(input)
    table = t.table("code", program.labels, program.variables + ["ran"])
    flows = t.table("flows", [], ["steps", "in the run"])
    analysis = StaticAnalysis(program, table, flows, t)
    analysis.block(program.body)
    if not analysis.found:
        t.note("No tainted value reaches a sink on any path through the program")
    t.note("Now one real run of the program, to see which lines execute and what the sinks really receive")
    real = Run(program, table)
    real.block(program.body)
    confirmed = 0
    for k in range(len(analysis.found)):
        if analysis.found[k] in real.happened:
            confirmed += 1
            flows.set_text(k, 1, "yes")
            flows.mark(k, 1, "target")
        else:
            flows.set_text(k, 1, "no")
            flows.mark(k, 1, "visited")
    t.set("flows reported", len(analysis.found))
    t.set("flows in the run", confirmed)
    if confirmed < len(analysis.found):
        t.note("A reported flow did not happen: the analysis follows both arms of every branch, whatever the "
               "condition says. It may raise a false alarm, but it does not miss a flow")
