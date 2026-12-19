"""Generators for the compiler and program-analysis topics of the ninth phase: SSA construction, register
allocation, abstract interpretation, symbolic execution, taint tracking, e-graphs, Datalog evaluation
and LR parsing."""

from algoviz import Prng

from . import generator


def pick(prng: Prng, items):
    return items[prng.next_int(len(items))]


def operand(prng: Prng, names: list[str], constants: list[str]) -> str:
    """A name if there is one and the coin says so, otherwise a constant."""
    if names and prng.next_int(4) > 0:
        return pick(prng, names)
    return pick(prng, constants)


# -- SSA construction -----------------------------------------------------------------------


@generator("developer-tools/ssa-construction")
def control_flow_graph(prng: Prng) -> dict:
    """2 to 8 blocks. Every block after the entry gets an edge from an earlier block, so all are
    reachable; a few more edges, some of them backwards, make joins and loops. No edge leads to
    the entry. Blocks hold up to three statements over five variables, some of them read before
    any assignment."""
    n = 2 + prng.next_int(7)
    edges: list[list[int]] = []
    for b in range(1, n):
        edges.append([prng.next_int(b), b])
    for _ in range(prng.next_int(n + 1)):
        edge = [prng.next_int(n), 1 + prng.next_int(n - 1)]
        if edge not in edges:
            edges.append(edge)
    names = ["a", "b", "c", "x", "y"][: 2 + prng.next_int(4)]
    constants = ["0", "1", "2", "7"]
    blocks = []
    for b in range(n):
        statements = []
        for _ in range(prng.next_int(3)):
            shape = prng.next_int(4)
            if shape == 0:
                expr = [operand(prng, names, constants)]
            elif shape == 1:
                expr = ["f(", pick(prng, names), ")"]
            else:
                expr = [operand(prng, names, constants), pick(prng, ["+", "-", "*"]), operand(prng, names, constants)]
            statements.append({"def": pick(prng, names), "expr": expr})
        leaving = sum(1 for u, _ in edges if u == b)
        if leaving == 0:
            statements.append({"expr": ["return", pick(prng, names)]})
        elif leaving > 1 and prng.next_int(3) > 0:
            statements.append({"expr": ["if", pick(prng, names), pick(prng, ["<", ">"]), pick(prng, constants)]})
        blocks.append(statements)
    nodes = [{"label": f"B{b + 1}", "x": (1 + b % 3) / 4, "y": (1 + b // 3) / 4} for b in range(n)]
    return {"cfg": {"directed": True, "nodes": nodes, "edges": edges}, "blocks": blocks}


# -- register allocation --------------------------------------------------------------------


@generator("developer-tools/register-allocation")
def straight_line_code(prng: Prng) -> dict:
    """3 to 11 statements over up to seven temporaries and 1 to 3 registers. Every temporary is
    written before it is read; some are written twice, some never read, and some statements
    assign nothing."""
    pool = ["a", "b", "c", "d", "e", "f", "g"][: 2 + prng.next_int(6)]
    written: list[str] = []
    code = []
    for _ in range(2 + prng.next_int(9)):
        shape = prng.next_int(6) if written else 0
        if shape == 0:
            expr = ["read(", ")"]
        elif shape == 1:
            expr = [pick(prng, written)]
        elif shape == 2:
            expr = ["g(", pick(prng, written), ",", pick(prng, written), ")"]
        else:
            expr = [pick(prng, written), pick(prng, ["+", "-", "*"]), operand(prng, written, ["1", "2"])]
        if written and prng.next_int(7) == 0:
            code.append({"expr": ["print(", pick(prng, written), ")"]})
            continue
        target = pick(prng, pool)
        code.append({"def": target, "expr": expr})
        if target not in written:
            written.append(target)
    if written:
        code.append({"expr": ["return", pick(prng, written)]})
    else:
        code.append({"def": "a", "expr": ["read(", ")"]})
    return {"registers": 1 + prng.next_int(3), "code": code}


# -- abstract interpretation ----------------------------------------------------------------


def position(column: int, row: int) -> dict:
    return {"x": (1 + column) / 4, "y": (1 + row) / 5}


@generator("developer-tools/abstract-interpretation")
def program_with_array(prng: Prng) -> dict:
    """A counting loop, a loop that counts down, or a branch that joins again, with an array access
    inside and sometimes after it. Start, step, limit and array length are small and random, so
    some accesses are in bounds and some are not. Widening is on or off, and the cap on block
    visits is sometimes too small to finish."""
    limit = 2 + prng.next_int(10)
    step = 1 + prng.next_int(3)
    length = max(1, limit - 2 + prng.next_int(5))
    widening = prng.next_int(3) > 0
    max_visits = 100 if prng.next_int(4) > 0 else 4 + prng.next_int(12)
    shape = prng.next_int(4)
    index = "i" if prng.next_int(3) > 0 else "j"
    access = [{"index": "i"}] if index == "i" else [{"def": "j", "expr": ["i", pick(prng, ["+", "-"]), "1"]},
                                                     {"index": "j"}]
    if shape == 3:  # a branch on a value nothing is known about, and a join
        nodes = [dict(label="B1", **position(1, 0)), dict(label="B2", **position(0, 1)),
                 dict(label="B3", **position(2, 1)), dict(label="B4", **position(1, 2))]
        edges = [[0, 1], [0, 2], [1, 3], [2, 3]]
        guards = [["n", "<", limit], ["n", ">=", limit], [], []]
        blocks = [[],
                  [{"def": "i", "expr": [str(prng.next_int(4))]}],
                  [{"def": "i", "expr": [str(limit - 1 + prng.next_int(3))]}],
                  access]
    else:
        after = [] if prng.next_int(2) == 0 else [{"index": "i"}]
        nodes = [dict(label="B1", **position(1, 0)), dict(label="B2", **position(1, 1)),
                 dict(label="B3", **position(2, 2)), dict(label="B4", **position(0, 2))]
        edges = [[0, 1], [1, 2], [2, 1], [1, 3]]
        if shape == 0:  # count up, strict comparison
            guards = [[], ["i", "<", limit], [], ["i", ">=", limit]]
            start, change = prng.next_int(4), ["i", "+", str(step)]
        elif shape == 1:  # count up, the limit included
            guards = [[], ["i", "<=", limit], [], ["i", ">", limit]]
            start, change = prng.next_int(4), ["i", "+", str(step)]
        else:  # count down
            guards = [[], ["i", ">", 0], [], ["i", "<=", 0]]
            start, change = limit, ["i", "-", str(step)]
        body = access + [{"def": "i", "expr": change}]
        if prng.next_int(4) == 0:  # change first, then index: the classic slip
            body = [{"def": "i", "expr": change}] + access
        blocks = [[{"def": "i", "expr": [str(start)]}], [], body, after]
    return {"cfg": {"directed": True, "nodes": nodes, "edges": edges}, "guards": guards, "blocks": blocks,
            "length": length, "widening": widening, "max_visits": max_visits}


# -- symbolic execution ---------------------------------------------------------------------


def symbolic_block(prng: Prng, inputs: list[str], known: list[str], depth: int, budget: list[int]) -> list[dict]:
    """A few statements. `known` holds the locals assigned on every path to this point, and
    `budget` the numbers of branches and loops that may still be added."""
    known = list(known)
    out: list[dict] = []
    for _ in range(1 + prng.next_int(3) + (2 if depth == 0 else 0)):
        shape = prng.next_int(8)
        values = inputs + known
        if shape < 3:
            form = prng.next_int(4)
            if form == 0:
                expr = [operand(prng, values, ["0", "1", "3"])]
            elif form == 1:
                expr = [pick(prng, ["2", "3"]), "*", pick(prng, values)]
            else:
                expr = [pick(prng, values), pick(prng, ["+", "-"]), operand(prng, values, ["1", "2", "5"])]
            target = pick(prng, ["u", "v", "w"])
            out.append({"def": target, "expr": expr})
            if target not in known:
                known.append(target)
        elif shape < 6 and budget[0] > 0 and depth < 3:
            budget[0] -= 1
            left = pick(prng, inputs) if prng.next_int(3) > 0 else pick(prng, values)
            condition = [left, pick(prng, ["<", "<=", ">", ">=", "==", "!="]), operand(prng, values, ["0", "2", "4"])]
            item = {"if": condition, "then": symbolic_block(prng, inputs, known, depth + 1, budget)}
            if prng.next_int(2) == 0:
                item["else"] = symbolic_block(prng, inputs, known, depth + 1, budget)
            out.append(item)
        elif shape == 6 and budget[1] > 0 and depth < 2:
            budget[1] -= 1
            counter = pick(prng, ["u", "v", "w"])
            out.append({"def": counter, "expr": [operand(prng, inputs, ["0", "1"])]})
            if counter not in known:
                known.append(counter)
            body = [{"def": counter, "expr": [counter, pick(prng, ["+", "-"]), "1"]}]
            if prng.next_int(3) == 0:
                body.append({"call": "fail"})
            out.append({"while": [counter, pick(prng, ["<", ">"]), operand(prng, inputs, ["0", "3"])], "do": body})
        elif prng.next_int(2 if depth > 0 else 6) == 0:
            out.append({"call": "fail"})
    return out


@generator("developer-tools/symbolic-execution")
def function_with_branches(prng: Prng) -> dict:
    """One or two inputs over a domain of at most ten values each, at most four branches and two
    loops, nested up to three deep, with a fail() here and there. Every expression is linear."""
    inputs = ["x", "y"][: 1 + prng.next_int(2)]
    budget = [1 + prng.next_int(4), prng.next_int(3)]
    lo = prng.next_int(2) * -3
    return {"inputs": inputs, "domain": [lo, lo + 3 + prng.next_int(7)], "unroll": 1 + prng.next_int(3),
            "body": symbolic_block(prng, inputs, [], 0, budget)}


# -- taint tracking -------------------------------------------------------------------------


def taint_block(prng: Prng, texts: list[str], helpers: list[str], depth: int, branches: list[int]) -> list[dict]:
    """Statements over text variables. `m` and `n` hold numbers and are only used in conditions."""
    texts = list(texts)
    out: list[dict] = []
    for _ in range(1 + prng.next_int(4) + (3 if depth == 0 else 0)):
        shape = prng.next_int(10) if texts else prng.next_int(4) // 3
        target = pick(prng, ["p", "q", "r", "s"])
        if shape == 0:
            out.append({"def": target, "call": "fetch", "args": [pick(prng, ["'inbox'", "'page'"])]})
        elif shape == 1:
            out.append({"def": target, "expr": [pick(prng, ["'hello'", "'ls'"])]})
        elif shape == 2:
            out.append({"def": target, "expr": [pick(prng, texts), "+", pick(prng, texts + ["'!'"])]})
        elif shape == 3:
            out.append({"def": target, "call": "quote", "args": [pick(prng, texts)]})
        elif shape == 4:
            out.append({"def": target, "call": "trim", "args": [pick(prng, texts)]})
        elif shape == 5 and helpers:
            out.append({"def": target, "call": pick(prng, helpers), "args": [pick(prng, texts)]})
        elif shape == 6 and branches[0] > 0 and depth < 2:
            branches[0] -= 1
            item = {"if": [pick(prng, ["m", "n"]), pick(prng, ["==", "!=", "<", ">"]), str(prng.next_int(3))],
                    "then": taint_block(prng, texts, helpers, depth + 1, branches)}
            if prng.next_int(2) == 0:
                item["else"] = taint_block(prng, texts, helpers, depth + 1, branches)
            out.append(item)
            continue  # what a branch assigns may not be assigned on the other path: do not read it later
        else:
            out.append({"call": pick(prng, ["send", "shell"]), "args": [pick(prng, texts)]})
            continue
        if target not in texts:
            texts.append(target)
    return out


@generator("developer-tools/taint-tracking")
def program_with_sources_and_sinks(prng: Prng) -> dict:
    """A main body of assignments, concatenations, calls to the source, the sanitiser, two sinks, an
    unknown function and up to two helper functions, with up to three branches on numbers."""
    functions = []
    for name in ["wrap", "clean"][: prng.next_int(3)]:
        body = []
        if name == "wrap":
            body.append({"def": "out", "expr": ["'<'", "+", "text"]})
        elif prng.next_int(2) == 0:
            body.append({"def": "out", "call": "quote", "args": ["text"]})
        else:
            body.append({"def": "out", "expr": ["'safe'"]})
            body.append({"call": "send", "args": ["text"]})
        functions.append({"name": name, "params": ["text"], "body": body, "result": "out"})
    body = [{"def": "m", "expr": [str(prng.next_int(3))]}, {"def": "n", "expr": [str(prng.next_int(3)), "+", "1"]}]
    body += taint_block(prng, [], [f["name"] for f in functions], 0, [prng.next_int(4)])
    return {"sources": ["fetch"], "sanitisers": ["quote"], "sinks": ["send", "shell"], "body": body,
            "functions": functions}


# -- e-graphs -------------------------------------------------------------------------------

REWRITES = [
    ("swap-plus", "(+ ?x ?y)", "(+ ?y ?x)"),
    ("swap-times", "(* ?x ?y)", "(* ?y ?x)"),
    ("regroup-plus", "(+ ?x (+ ?y ?z))", "(+ (+ ?x ?y) ?z)"),
    ("plus-zero", "(+ ?x 0)", "?x"),
    ("times-one", "(* ?x 1)", "?x"),
    ("times-zero", "(* ?x 0)", "0"),
    ("shift", "(* ?x 2)", "(<< ?x 1)"),
    ("regroup", "(/ (* ?x ?y) ?z)", "(* ?x (/ ?y ?z))"),
    ("self-divide", "(/ ?x ?x)", "1"),
    ("spread", "(* ?x (+ ?y ?z))", "(+ (* ?x ?y) (* ?x ?z))"),
    ("gather", "(+ (* ?x ?y) (* ?x ?z))", "(* ?x (+ ?y ?z))"),
    ("double", "(+ ?x ?x)", "(* ?x 2)"),
]


def random_term(prng: Prng, depth: int) -> tuple[str, int]:
    """A term in bracketed prefix form, and the number of operators and leaves in it."""
    if depth == 0 or prng.next_int(4) == 0:
        return pick(prng, ["a", "b", "c", "0", "1", "2"]), 1
    left, left_size = random_term(prng, depth - 1)
    shape = prng.next_int(12)
    if shape < 4:  # a form that some rule is written for
        op, right = [("*", "2"), ("+", "0"), ("*", "1"), ("*", "0")][shape]
        return f"({op} {left} {right})", 2 + left_size
    if shape < 6:
        return f"({'/' if shape == 4 else '+'} {left} {left})", 1 + 2 * left_size
    right, right_size = random_term(prng, depth - 1)
    return f"({pick(prng, ['+', '+', '*', '*', '/'])} {left} {right})", 1 + left_size + right_size


@generator("developer-tools/e-graph")
def expression_and_rules(prng: Prng) -> dict:
    """An expression up to three operators deep, up to eight of twelve rewrite rules in random
    order, random positive costs, and limits that are sometimes generous and sometimes tight."""
    expression, size = random_term(prng, 1 + prng.next_int(3))
    rules = []
    for _ in range(1 + prng.next_int(8)):
        name, lhs, rhs = pick(prng, REWRITES)
        if all(rule["name"] != name for rule in rules):
            rules.append({"name": name, "lhs": lhs, "rhs": rhs})
    costs = {op: 1 + prng.next_int(8) for op in ["*", "/", "<<", "+"]}
    return {"expression": expression, "rules": rules, "costs": costs, "max_nodes": size + prng.next_int(26),
            "max_iterations": 1 + prng.next_int(5), "max_greedy_steps": 1 + prng.next_int(6)}


# -- Datalog --------------------------------------------------------------------------------

CLOSURES = [
    [{"head": ["reaches", "X", "Y"], "body": [["calls", "X", "Y"]]},
     {"head": ["reaches", "X", "Z"], "body": [["calls", "X", "Y"], ["reaches", "Y", "Z"]]}],
    [{"head": ["reaches", "X", "Y"], "body": [["calls", "X", "Y"]]},
     {"head": ["reaches", "X", "Z"], "body": [["reaches", "X", "Y"], ["calls", "Y", "Z"]]}],
    [{"head": ["reaches", "X", "Y"], "body": [["calls", "X", "Y"]]},
     {"head": ["reaches", "X", "Z"], "body": [["reaches", "X", "Y"], ["reaches", "Y", "Z"]]}],
]


@generator("developer-tools/datalog-evaluation")
def call_graph_and_rules(prng: Prng) -> dict:
    """3 to 7 functions with random calls, cycles and self-calls included; one of three ways to
    write the transitive closure, sometimes with rules that join two relations or name a
    constant; a random query; one method or both, in either order."""
    names = ["main", "load", "parse", "save", "wipe", "log", "exit"][: 3 + prng.next_int(5)]
    n = len(names)
    edges: list[list[int]] = []
    for _ in range(prng.next_int(2 * n)):
        edge = [prng.next_int(n), prng.next_int(n)]
        if edge not in edges:
            edges.append(edge)
    nodes = [{"label": names[u], "x": (1 + u % 4) / 5, "y": (1 + u // 4) / 3} for u in range(n)]
    facts = [["deletes", pick(prng, names)] for _ in range(prng.next_int(3))]
    rules = [dict(rule) for rule in pick(prng, CLOSURES)]
    if facts and prng.next_int(2) == 0:
        rules.append({"head": ["risky", "X"], "body": [["reaches", "X", "Y"], ["deletes", "Y"]]})
    if prng.next_int(4) == 0:
        rules.append({"head": ["mutual", "X", "Y"], "body": [["reaches", "X", "Y"], ["reaches", "Y", "X"]]})
    if prng.next_int(4) == 0:
        rules.append({"head": ["entry", "X"], "body": [["calls", names[0], "X"]]})
    queries = [["reaches", "X", pick(prng, names)], ["reaches", pick(prng, names), "Y"], ["reaches", "X", "X"],
               ["risky", "X"], ["reaches", names[0], names[n - 1]]]
    methods = pick(prng, [["naive"], ["semi-naive"], ["naive", "semi-naive"], ["semi-naive", "naive"]])
    return {"functions": {"directed": True, "nodes": nodes, "edges": edges}, "edge_relation": "calls",
            "facts": facts, "rules": rules, "query": pick(prng, queries), "methods": methods}


# -- LR parsing -----------------------------------------------------------------------------

GRAMMARS = [
    [["E", "E+T"], ["E", "T"], ["T", "T*F"], ["T", "F"], ["F", "(E)"], ["F", "x"]],
    [["S", "(S)"], ["S", "x"]],
    [["L", "L,E"], ["L", "E"], ["E", "x"], ["E", "[L]"]],
    [["S", "aSb"], ["S", "ab"]],
    [["S", "Ax"], ["S", "By"], ["A", "z"], ["B", "z"]],
    [["E", "E+E"], ["E", "x"]],
    [["S", "iSeS"], ["S", "iS"], ["S", "x"]],
    [["S", "L=R"], ["S", "R"], ["L", "*R"], ["L", "x"], ["R", "L"]],
]


def sentence(prng: Prng, rules: list[list[str]], symbol: str, depth: int) -> str:
    """A random string that the symbol derives. Deep down, the first shortest rule is taken."""
    if not "A" <= symbol <= "Z":
        return symbol
    choices = [body for head, body in rules if head == symbol]
    if depth <= 0:
        fewest = min(sum(1 for s in body if "A" <= s <= "Z") for body in choices)
        choices = [body for body in choices if sum(1 for s in body if "A" <= s <= "Z") == fewest]
        choices = [min(choices, key=len)]
    body = pick(prng, choices)
    return "".join(sentence(prng, rules, s, depth - 1) for s in body)


@generator("strings/lr-parsing")
def grammar_and_input(prng: Prng) -> dict:
    """One of eight small grammars, three of which have conflicts, and an input of at most 14
    tokens: a sentence of the grammar, a sentence with one token changed, added or removed, or
    random tokens."""
    rules = GRAMMARS[prng.next_int(len(GRAMMARS) + 5) % len(GRAMMARS)]  # the first five twice as often
    terminals = sorted({s for _, body in rules for s in body if not "A" <= s <= "Z"})
    kind = prng.next_int(4)
    if kind == 3:
        text = "".join(pick(prng, terminals) for _ in range(prng.next_int(7)))
    else:
        text = sentence(prng, rules, rules[0][0], 1 + prng.next_int(4))
        if kind > 0 and text:
            at = prng.next_int(len(text))
            change = prng.next_int(3)
            if change == 0:
                text = text[:at] + text[at + 1:]
            elif change == 1:
                text = text[:at] + pick(prng, terminals + ["?"]) + text[at:]
            else:
                text = text[:at] + pick(prng, terminals) + text[at + 1:]
    return {"rules": rules, "input": text[:14]}
