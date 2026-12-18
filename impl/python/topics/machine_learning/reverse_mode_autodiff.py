"""Reverse-mode automatic differentiation: one forward pass for the values, one backward pass for every derivative.

An expression is a graph: inputs, and operations whose operands are earlier nodes. The forward pass fills in
each node's value in order. The backward pass starts with gradient 1 at the output and walks the nodes in
reverse; each node hands its gradient to its operands, multiplied by the local slope of its own operation.
A node used twice receives two contributions, and they add.
"""

from algoviz import TracedGraph, Tracer, fmath


def operand_lists(graph: TracedGraph) -> list[list[int]]:
    """Each node's operands: the nodes with an edge into it, in input order."""
    operands = [[] for _ in range(graph.size())]
    for u, v, _ in graph.edges():
        operands[v].append(u)
    return operands


def evaluate(op: str, args: list[float]) -> float:
    """The value of one operation."""
    if op == "add":
        total = 0.0
        for a in args:
            total += a
        return total
    if op == "mul":
        product = 1.0
        for a in args:
            product *= a
        return product
    if op == "tanh":
        return fmath.tanh(args[0])
    return fmath.exp(args[0])


def local_slope(op: str, args: list[float], value: float, k: int) -> float:
    """How fast one operation's result changes with its k-th operand, the others held still."""
    if op == "add":
        return 1.0
    if op == "mul":
        product = 1.0  # the product of all the other operands
        for j in range(len(args)):
            if j != k:
                product *= args[j]
        return product
    if op == "tanh":
        return 1.0 - value * value
    return value  # exp is its own slope


def describe(graph: TracedGraph, op: str, node: int, operands: list[int]) -> str:
    """The node as a formula, such as "q = x + y"."""
    names = [graph.label(u) for u in operands]
    if op == "add":
        return graph.label(node) + " = " + " + ".join(names)
    if op == "mul":
        return graph.label(node) + " = " + " * ".join(names)
    return graph.label(node) + " = " + op + "(" + names[0] + ")"


def forward(graph: TracedGraph, ops: list[str], operands: list[list[int]], inputs: list[float], t: Tracer) -> list[float]:
    """Fill in every node's value. The nodes are listed in an order in which operands come first."""
    values = [0.0] * graph.size()
    next_input = 0
    for node in range(graph.size()):
        graph.mark_node(node, "active")
        if ops[node] == "input":
            values[node] = float(inputs[next_input])
            next_input += 1
        else:
            t.note(describe(graph, ops[node], node, operands[node]))
            for u in operands[node]:
                graph.inspect(u, node)
            values[node] = evaluate(ops[node], [values[u] for u in operands[node]])
        graph.set_value(node, values[node])
        graph.mark_node(node, "done")
    return values


def brief(x: float) -> str:
    """A number with at most three decimals, written out by hand so every language prints the same text."""
    scaled = int((x if x >= 0.0 else -x) * 1000.0 + 0.5)
    if scaled == 0:
        return "0"
    text = str(scaled // 1000)
    fraction = scaled % 1000
    if fraction > 0:
        digits = str(1000 + fraction)[1:]
        while digits.endswith("0"):
            digits = digits[:-1]
        text += "." + digits
    return "-" + text if x < 0.0 else text


def backward(graph: TracedGraph, ops: list[str], operands: list[list[int]], values: list[float]) -> list[float]:
    """The derivative of the last node with respect to every node, in one sweep from the output back."""
    gradients = [0.0] * graph.size()
    reached = [False] * graph.size()
    output = graph.size() - 1
    gradients[output] = 1.0  # the output changes one for one with itself
    reached[output] = True
    graph.set_value(output, 1.0)
    for node in range(output, -1, -1):
        # Every node that uses this one has already been handled, so its gradient is complete.
        graph.mark_node(node, "active")
        if not reached[node]:
            graph.set_value(node, 0.0)  # the output does not depend on this node at all
        args = [values[u] for u in operands[node]]
        for k in range(len(operands[node])):
            u = operands[node][k]
            slope = local_slope(ops[node], args, values[node], k)
            graph.label_edge(u, node, brief(slope))
            gradients[u] += gradients[node] * slope
            graph.set_value(u, gradients[u])
            if not reached[u]:
                graph.mark_node(u, "frontier")
                reached[u] = True
        graph.mark_node(node, "done")
    return gradients


def run(input: dict, t: Tracer) -> None:
    ops = input["ops"]
    t.legend("frontier", "Gradient still collecting")
    value_graph = t.graph("values", input["graph"])
    operands = operand_lists(value_graph)
    values = forward(value_graph, ops, operands, input["inputs"], t)
    t.set("output", values[value_graph.size() - 1])

    t.note("Backward pass: the output's gradient is 1; each node passes its gradient back, times the slope on the edge")
    gradient_graph = t.graph("gradients", input["graph"])
    gradients = backward(gradient_graph, ops, operands, values)
    output = gradient_graph.size() - 1
    for node in range(gradient_graph.size()):
        if ops[node] == "input":
            t.set("d" + gradient_graph.label(output) + "/d" + gradient_graph.label(node), gradients[node])
