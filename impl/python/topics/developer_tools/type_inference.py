"""Type inference by unification: give every part of an expression a type variable, write down the
equations the expression's shape demands between them, and solve the equations one at a time by
building up a substitution."""

from algoviz import TracedNode, Tracer


class Type:
    """A type: a variable t0, t1, ..., a base type (int or bool), or a function type left -> right."""

    def __init__(self, kind: str, number: int = 0, name: str = "", left: "Type | None" = None,
                 right: "Type | None" = None) -> None:
        self.kind = kind  # "var", "base" or "fun"
        self.number = number
        self.name = name
        self.left = left
        self.right = right


INT = Type("base", name="int")
BOOL = Type("base", name="bool")


def function(left: Type, right: Type) -> Type:
    return Type("fun", left=left, right=right)


def show(ty: Type) -> str:
    """A type as text; a function type on the left of an arrow gets brackets."""
    if ty.kind == "var":
        return f"t{ty.number}"
    if ty.kind == "base":
        return ty.name
    left = show(ty.left)
    if ty.left.kind == "fun":
        left = f"({left})"
    return f"{left} -> {show(ty.right)}"


class Inference:
    """The equations collected from an expression and the substitution that solves them so far."""

    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.variables = 0
        self.left: list[Type] = []  # equation k says left[k] = right[k]
        self.right: list[Type] = []
        self.origin: list[TracedNode] = []  # the part of the expression each equation came from
        self.binding: list[Type | None] = []  # binding[v] is what variable v stands for, once known
        self.nodes: list[TracedNode] = []  # every part of the expression, in the order they were met
        self.node_label: list[str] = []
        self.node_type: list[Type] = []
        self.tree = t.nodes("expression", layout="tree")
        self.equations = t.table("equations", [], ["number"])
        self.substitution = t.table("substitution", [], ["from equation"])

    def fresh(self) -> Type:
        """A type variable not used before."""
        self.variables += 1
        self.binding.append(None)
        return Type("var", number=self.variables - 1)

    def require(self, left: Type, right: Type, origin: TracedNode) -> None:
        """Add the equation left = right to the list."""
        self.left.append(left)
        self.right.append(right)
        self.origin.append(origin)
        row = self.equations.add_row(f"{show(left)} = {show(right)}")
        self.equations.set(row, 0, row + 1)

    def node(self, label: str) -> tuple[TracedNode, Type]:
        """A node of the expression tree and the type variable that stands for its type."""
        view = self.tree.create(0, label)
        ty = self.fresh()
        view.note(show(ty))
        self.nodes.append(view)
        self.node_label.append(label)
        self.node_type.append(ty)
        return view, ty

    def generate(self, expression: list, names: list[str], types: list[Type]) -> tuple[TracedNode, Type]:
        """Walk the expression, giving each part a type variable and writing down what its shape demands.
        `names` and `types` are the variables in scope, innermost last. Returns the part's node and type."""
        kind = expression[0]
        if kind == "int":
            view, ty = self.node(str(expression[1]))
            self.require(ty, INT, view)
        elif kind == "true" or kind == "false":
            view, ty = self.node(kind)
            self.require(ty, BOOL, view)
        elif kind == "var":
            view, ty = self.node(expression[1])
            position = len(names) - 1
            while position >= 0 and names[position] != expression[1]:
                position -= 1
            if position < 0:
                raise ValueError(f"{expression[1]} is not defined")
            self.require(ty, types[position], view)
        elif kind == "fun":  # fun x. body
            view, ty = self.node(f"fun {expression[1]}")
            parameter = self.fresh()
            names.append(expression[1])
            types.append(parameter)
            body_view, body = self.generate(expression[2], names, types)
            names.pop()
            types.pop()
            view.set_child("0", body_view)
            self.require(ty, function(parameter, body), view)
        elif kind == "app":  # f x
            view, ty = self.node("apply")
            callee_view, callee = self.generate(expression[1], names, types)
            view.set_child("0", callee_view)
            argument_view, argument = self.generate(expression[2], names, types)
            view.set_child("1", argument_view)
            self.require(callee, function(argument, ty), view)
        elif kind == "add":  # a + b
            view, ty = self.node("+")
            first_view, first = self.generate(expression[1], names, types)
            view.set_child("0", first_view)
            second_view, second = self.generate(expression[2], names, types)
            view.set_child("1", second_view)
            self.require(first, INT, view)
            self.require(second, INT, view)
            self.require(ty, INT, view)
        elif kind == "if":  # if c then a else b
            view, ty = self.node("if")
            condition_view, condition = self.generate(expression[1], names, types)
            view.set_child("0", condition_view)
            then_view, then = self.generate(expression[2], names, types)
            view.set_child("1", then_view)
            else_view, otherwise = self.generate(expression[3], names, types)
            view.set_child("2", else_view)
            self.require(condition, BOOL, view)
            self.require(then, otherwise, view)
            self.require(ty, then, view)
        else:
            raise ValueError(f"unknown kind of expression: {kind}")
        return view, ty

    def resolve(self, ty: Type) -> Type:
        """Follow the substitution from a variable to what it stands for, as far as it is known."""
        while ty.kind == "var" and self.binding[ty.number] is not None:
            ty = self.binding[ty.number]
        return ty

    def occurs(self, variable: int, ty: Type) -> bool:
        """Whether a variable appears anywhere inside a type, once the substitution is applied."""
        ty = self.resolve(ty)
        if ty.kind == "var":
            return ty.number == variable
        if ty.kind == "fun":
            return self.occurs(variable, ty.left) or self.occurs(variable, ty.right)
        return False

    def apply(self, ty: Type) -> Type:
        """A type with every solved variable replaced by what it stands for, all the way down."""
        ty = self.resolve(ty)
        if ty.kind == "fun":
            return function(self.apply(ty.left), self.apply(ty.right))
        return ty

    def bind(self, variable: int, ty: Type, equation: int) -> None:
        """Extend the substitution: from now on the variable stands for the type."""
        self.binding[variable] = ty
        row = self.substitution.add_row(f"t{variable} := {show(ty)}")
        self.substitution.set(row, 0, equation + 1)

    def solve(self) -> str:
        """Unify the two sides of each equation in turn; equations between function types add two more.
        Returns "" when every equation holds, or a description of the first one that cannot."""
        k = 0
        while k < len(self.left):
            self.equations.mark(k, 0, "active")
            left = self.resolve(self.left[k])
            right = self.resolve(self.right[k])
            self.t.set("unify", f"{show(left)} with {show(right)}")
            problem = ""
            if left.kind == "var" and right.kind == "var" and left.number == right.number:
                pass  # the two sides are already the same variable
            elif left.kind == "var":
                if self.occurs(left.number, right):
                    problem = f"t{left.number} = {show(self.apply(right))} would make t{left.number} contain itself"
                else:
                    self.bind(left.number, right, k)
            elif right.kind == "var":
                if self.occurs(right.number, left):
                    problem = f"t{right.number} = {show(self.apply(left))} would make t{right.number} contain itself"
                else:
                    self.bind(right.number, left, k)
            elif left.kind == "fun" and right.kind == "fun":
                self.require(left.left, right.left, self.origin[k])
                self.require(left.right, right.right, self.origin[k])
            elif left.kind != right.kind or left.name != right.name:
                problem = f"{show(left)} cannot equal {show(right)}"
            if problem != "":
                self.equations.mark(k, 0, "rejected")
                self.origin[k].mark("rejected")
                return f"equation {k + 1} cannot hold: {problem}"
            self.equations.mark(k, 0, "visited")
            k += 1
        self.t.set("unify", None)
        return ""


def run(input: dict, t: Tracer) -> None:
    t.legend("rejected", "Cannot hold")
    t.legend("visited", "Solved")
    t.legend("done", "Typed")
    t.note(f"Expression: {input['text']}")
    inference = Inference(t)
    _, whole = inference.generate(input["expression"], [], [])
    problem = inference.solve()
    if problem != "":
        t.note(f"Type error, {problem}")
        return
    for k in range(len(inference.nodes)):
        inference.nodes[k].mark("done")
        variable = show(inference.node_type[k])
        t.note(f"{variable} = {show(inference.apply(inference.node_type[k]))}, the type of {inference.node_label[k]}")
    t.note(f"The expression has type {show(inference.apply(whole))}")
