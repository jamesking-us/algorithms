"""Generators for the reasoning topics of the ninth phase: clause-learning SAT, Prolog-style resolution,
program synthesis by example, automated program repair, RRT motion planning, imitation learning,
actor-critic and belief propagation."""

from algoviz import Prng

from . import generator


@generator("game-search/cdcl-sat-solver")
def formula(prng: Prng) -> dict:
    """2 to 7 variables and 1 to 14 clauses of 1 to 3 different variables each, solved with or without
    learning. About half of these formulas are unsatisfiable when there are many clauses."""
    variables = 2 + prng.next_int(6)
    clauses = []
    for _ in range(1 + prng.next_int(14)):
        chosen = list(range(1, variables + 1))
        prng.shuffle(chosen)
        width = 1 + prng.next_int(min(3, variables))
        clauses.append([v if prng.next_int(2) == 0 else -v for v in chosen[:width]])
    return {"variables": variables, "learning": prng.next_int(4) != 0, "clauses": clauses}


@generator("game-search/sld-resolution")
def logic_program(prng: Prng) -> dict:
    """Facts for a two-place relation `p` and a one-place `q` over up to four constants, a few rules built
    on them (a join, a filter, and a recursive closure whose clauses come in either order and whose body
    is sometimes left-recursive), and a query with constants or variables. Rules are safe: every variable
    of a head occurs in its body. Limits on depth and steps keep runaway searches short."""
    constants = ["a", "b", "c", "d"][: 2 + prng.next_int(3)]

    def constant() -> str:
        return constants[prng.next_int(len(constants))]

    program = []
    for _ in range(1 + prng.next_int(5)):
        program.append([["p", constant(), constant()]])
    for _ in range(prng.next_int(3)):
        program.append([["q", constant()]])
    rules = []
    if prng.next_int(2) == 0:
        rules.append([["r", "X", "Y"], ["p", "X", "Z"], ["p", "Z", "Y"]])
    if prng.next_int(2) == 0:
        rules.append([["s", "X"], ["p", "X", "Y"], ["q", "Y"]])
    if prng.next_int(3) != 0:
        base = [["t", "X", "Y"], ["p", "X", "Y"]]
        kind = prng.next_int(4)
        step = [["t", "X", "Y"], ["t", "X", "Z"], ["p", "Z", "Y"]] if kind == 0 else [["t", "X", "Y"], ["p", "X", "Z"], ["t", "Z", "Y"]]
        rules += [step, base] if prng.next_int(2) == 0 else [base, step]
    prng.shuffle(rules)
    program += rules
    if prng.next_int(4) == 0:
        prng.shuffle(program)
    heads = [[clause[0][0], len(clause[0]) - 1] for clause in program]

    def goal(variables: list[str]) -> list[str]:
        name, arity = heads[prng.next_int(len(heads))]
        return [name] + [variables[prng.next_int(len(variables))] if prng.next_int(3) != 0 else constant() for _ in range(arity)]

    query = [goal(["V", "W"])]
    if prng.next_int(3) == 0:
        query.append(goal(["W", "U"]))
    return {"program": program, "query": query, "depth_limit": 3 + prng.next_int(6), "step_limit": 20 + prng.next_int(140)}


@generator("developer-tools/program-synthesis")
def examples_to_fit(prng: Prng) -> dict:
    """One or two inputs, up to two small constants, two to four operators and one to four examples.
    The wanted outputs usually come from a small expression of the language, sometimes with one output
    changed so that nothing fits, and the search runs with or without pruning under small limits."""
    names = ["x", "y"][: 1 + prng.next_int(2)]
    constants = [[1], [0, 1], [2], [1, 3], []][prng.next_int(5)]
    operators = ["+", "-", "*", "max"]
    prng.shuffle(operators)
    operators = operators[: 2 + prng.next_int(3)]

    def hidden(args: list[int]) -> int:
        a = args[0]
        b = args[len(args) - 1]
        return [a * a - b, a + b + 1, a * b + a, max(a, b) - 1, 2 * a, a - b * b, a * a * a + 1][shape]

    shape = prng.next_int(7)
    examples = []
    for _ in range(1 + prng.next_int(4)):
        args = [prng.next_int(8) - 3 for _ in names]
        examples.append({"args": args, "want": hidden(args)})
    if prng.next_int(5) == 0:
        examples[prng.next_int(len(examples))]["want"] += 1
    held_out = []
    for _ in range(prng.next_int(3)):
        args = [prng.next_int(8) - 3 for _ in names]
        held_out.append({"args": args, "want": hidden(args)})
    return {
        "inputs": names,
        "constants": constants,
        "operators": operators,
        "prune": prng.next_int(3) != 0,
        "detail_size": [1, 3, 5][prng.next_int(3)],
        "max_size": [1, 3, 5, 7][prng.next_int(4)],
        "max_candidates": 20 + prng.next_int(500),
        "examples": examples,
        "held_out": held_out,
    }


@generator("developer-tools/automated-program-repair")
def broken_program(prng: Prng) -> dict:
    """A program of 2 to 5 lines over two inputs, some lines guarded by an earlier result, with one small
    change made to it (sometimes none, sometimes two), and 1 to 5 tests whose expected values come from
    the program before the change."""
    from topics.developer_tools.automated_program_repair import execute, patches_at

    names = ["a", "b"]
    known = list(names)
    program = []
    products = 0

    def operand() -> str:
        return str(prng.next_int(13) - 2) if prng.next_int(3) == 0 else known[prng.next_int(len(known))]

    for index in range(2 + prng.next_int(4)):
        when = ""
        if index > 0 and prng.next_int(3) == 0:
            when = ("!" if prng.next_int(2) == 0 else "") + known[prng.next_int(len(known))]
        if prng.next_int(2) == 0:
            op = ["<", "<=", ">", ">=", "==", "!="][prng.next_int(6)]
        else:
            op = ["+", "-", "*"][prng.next_int(3)]
            if op == "*":
                products += 1
                if products > 2:  # keep every value far inside 32 bits
                    op = "+"
        result = f"t{index}" if prng.next_int(4) != 0 else known[2 + prng.next_int(len(known) - 2)] if len(known) > 2 else f"t{index}"
        program.append([when, result, operand(), op, operand()])
        if result not in known:
            known.append(result)
    tests = []
    for _ in range(1 + prng.next_int(5)):
        args = [prng.next_int(13) - 2, prng.next_int(13) - 2]
        tests.append({"args": args, "expect": execute(program, names, args)[0]})
    held_out = []
    for _ in range(prng.next_int(3)):
        args = [prng.next_int(13) - 2, prng.next_int(13) - 2]
        held_out.append({"args": args, "expect": execute(program, names, args)[0]})
    broken = [list(line) for line in program]
    for _ in range([1, 1, 1, 1, 0, 2][prng.next_int(6)]):
        at = prng.next_int(len(broken))
        changes = patches_at(broken[at])
        if changes:
            column, text = changes[prng.next_int(len(changes))]
            broken[at][column] = text
    return {"inputs": names, "program": broken, "tests": tests, "held_out": held_out}


@generator("game-search/rrt-motion-planning")
def obstacle_course(prng: Prng) -> dict:
    """A 10 by 10 plane with up to three rectangles on a grid of tenths, a start and a goal outside them,
    and a short run with one of several step lengths and goal biases."""

    def tenths(low: int, high: int) -> float:
        return (low + prng.next_int(high - low + 1)) / 10.0

    obstacles = []
    for _ in range(prng.next_int(4)):
        x, y = tenths(5, 80), tenths(5, 80)
        obstacles.append([x, y, min(9.5, x + tenths(2, 40)), min(9.5, y + tenths(2, 40))])

    def free_point() -> list[float]:
        for _ in range(50):
            x, y = tenths(0, 100), tenths(0, 100)
            if all(x < box[0] or x > box[2] or y < box[1] or y > box[3] for box in obstacles):
                return [x, y]
        return [0.0, 0.0]  # no rectangle reaches the corner

    return {
        "plane": {"x_min": 0, "x_max": 10, "y_min": 0, "y_max": 10},
        "obstacles": obstacles,
        "start": free_point(),
        "goal": free_point(),
        "step": [0.5, 1.0, 2.0][prng.next_int(3)],
        "goal_radius": [0.5, 1.0][prng.next_int(2)],
        "goal_bias": [0.0, 0.1, 0.3, 1.0][prng.next_int(4)],
        "max_samples": 5 + prng.next_int(120),
        "detail": prng.next_int(10),
        "seed": prng.next_int(1_000_000),
    }


def small_world(prng: Prng) -> tuple[dict, list[int], list[int]]:
    """A grid of 2 to 4 rows and 2 to 6 columns with a few walls, and two different open cells in it."""
    rows = 2 + prng.next_int(3)
    cols = 2 + prng.next_int(5)
    cells = list(range(rows * cols))
    prng.shuffle(cells)
    walls = set()
    for cell in cells[2:]:
        if prng.next_int(5) == 0:
            walls.add(cell)
    lines = ["".join("#" if r * cols + c in walls else "." for c in range(cols)) for r in range(rows)]
    return {"cells": lines}, [cells[0] // cols, cells[0] % cols], [cells[1] // cols, cells[1] % cols]


@generator("game-search/imitation-learning")
def sloping_world(prng: Prng) -> dict:
    """A small world, a start and a goal (not always reachable), a slip rate that is sometimes zero, and
    a few rounds of cloning or DAgger."""
    world, start, goal = small_world(prng)
    return {
        "world": world,
        "start": start,
        "goal": goal,
        "slip": [0.0, 0.1, 0.3, 0.6][prng.next_int(4)],
        "method": ["cloning", "dagger"][prng.next_int(2)],
        "demos": 1 + prng.next_int(3),
        "rounds": prng.next_int(5),
        "rollouts": 1 + prng.next_int(3),
        "trials": 1 + prng.next_int(20),
        "max_steps": 1 + prng.next_int(20),
        "seed": prng.next_int(1_000_000),
    }


@generator("game-search/actor-critic")
def actor_critic_world(prng: Prng) -> dict:
    """A small world, a start and a goal (not always reachable), and a short run of actor-critic,
    REINFORCE or both at one of several pairs of learning rates."""
    world, start, goal = small_world(prng)
    return {
        "world": world,
        "start": start,
        "goal": goal,
        "step_reward": [-1.0, -0.1][prng.next_int(2)],
        "discount": [1.0, 0.9, 0.5][prng.next_int(3)],
        "actor_rate": [0.01, 0.05, 0.3, 1.0][prng.next_int(4)],
        "critic_rate": [0.002, 0.1, 0.5, 1.0][prng.next_int(4)],
        "methods": [["actor-critic"], ["reinforce"], ["actor-critic", "reinforce"], ["reinforce", "actor-critic"]][prng.next_int(4)],
        "episodes": 1 + prng.next_int(40),
        "max_steps": 1 + prng.next_int(20),
        "chart_every": 1 + prng.next_int(8),
        "seed": prng.next_int(1_000_000),
    }


@generator("machine-learning/belief-propagation")
def graphical_model(prng: Prng) -> dict:
    """2 to 6 binary variables joined into a random tree, sometimes with one or two more edges that
    close loops, with evidence on some variables and a table of positive weights on every edge."""
    count = 2 + prng.next_int(5)
    levels = [0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9]

    def weight() -> float:
        return levels[prng.next_int(len(levels))]

    pairs = [[prng.next_int(v), v] for v in range(1, count)]
    for _ in range(prng.next_int(3)):
        u, v = prng.next_int(count), prng.next_int(count)
        if u != v and [u, v] not in pairs and [v, u] not in pairs:
            pairs.append([u, v])
    edges = [[u, v, [[weight(), weight()], [weight(), weight()]]] for u, v in pairs]
    evidence = [[weight(), weight()] if prng.next_int(2) == 0 else [0.5, 0.5] for _ in range(count)]
    variables = [{"label": "ABCDEF"[i], "x": 0.1 + 0.8 * (i % 3) / 2, "y": 0.2 + 0.6 * (i // 3)} for i in range(count)]
    return {
        "variables": variables,
        "evidence": evidence,
        "edges": edges,
        "max_rounds": 1 + prng.next_int(30),
        "tolerance": 0.001,
        "watch": prng.next_int(count),
    }
