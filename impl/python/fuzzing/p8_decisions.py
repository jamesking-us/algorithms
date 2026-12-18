from algoviz import Prng

from . import generator


def small_world(prng: Prng, places: int) -> tuple[dict, list[list[int]]]:
    """A grid of 2 to 4 rows and columns with a few walls, and `places` different open cells in it."""
    rows = 2 + prng.next_int(3)
    cols = 2 + prng.next_int(3)
    cells = list(range(rows * cols))
    prng.shuffle(cells)
    chosen = cells[:places]
    walls = set()
    for cell in cells[places:]:
        if prng.next_int(5) == 0:
            walls.add(cell)
    lines = ["".join("#" if r * cols + c in walls else "." for c in range(cols)) for r in range(rows)]
    return {"cells": lines}, [[cell // cols, cell % cols] for cell in chosen]


@generator("game-search/policy-gradient")
def policy_gradient_world(prng: Prng) -> dict:
    """A small world, a start and a goal (not always reachable), and a short run of training with or
    without a baseline at one of several learning rates and reward scales."""
    world, (start, goal) = small_world(prng, 2)
    return {
        "world": world,
        "start": start,
        "goal": goal,
        "step_reward": [-1.0, -0.1, 0.0][prng.next_int(3)],
        "goal_reward": [0.0, 1.0, 10.0][prng.next_int(3)],
        "discount": [1.0, 0.9, 0.5][prng.next_int(3)],
        "learning_rate": [0.01, 0.05, 0.3, 2.0][prng.next_int(4)],
        "baseline": prng.next_int(2) == 0,
        "episodes": 1 + prng.next_int(40),
        "max_steps": 1 + prng.next_int(20),
        "chart_every": 1 + prng.next_int(8),
        "seed": prng.next_int(1_000_000),
    }


@generator("game-search/reward-hacking")
def bonus_world(prng: Prng) -> dict:
    """A small world with a start, a goal and a checkpoint, a bonus that is sometimes zero, sometimes paid
    once and sometimes every time, and a short run of Q-learning."""
    world, (start, goal, checkpoint) = small_world(prng, 3)
    return {
        "world": world,
        "start": start,
        "goal": goal,
        "checkpoint": checkpoint,
        "goal_reward": 1 + prng.next_int(20),
        "bonus": prng.next_int(6),
        "pay_once": prng.next_int(2) == 0,
        "discount": [0.5, 0.9, 0.97, 1.0][prng.next_int(4)],
        "learning_rate": [0.1, 0.5, 1.0][prng.next_int(3)],
        "epsilon": [0.0, 0.1, 0.3, 1.0][prng.next_int(4)],
        "episodes": 1 + prng.next_int(60),
        "max_steps": 1 + prng.next_int(30),
        "walk_steps": 1 + prng.next_int(20),
        "seed": prng.next_int(1_000_000),
    }


@generator("game-search/thompson-sampling")
def ab_test(prng: Prng) -> dict:
    """Two to four variants with rates from 0 to 1 inclusive, either strategy, and up to 120 visitors."""
    rates = []
    for _ in range(2 + prng.next_int(3)):
        kind = prng.next_int(6)
        rates.append(0.0 if kind == 0 else 1.0 if kind == 1 else prng.next_int(101) / 100)
    return {
        "plane": {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1.5},
        "rates": rates,
        "strategy": "split" if prng.next_int(3) == 0 else "thompson",
        "visitors": 1 + prng.next_int(120),
        "shown": prng.next_int(7),
        "report_every": 1 + prng.next_int(25),
        "seed": prng.next_int(1_000_000),
    }


@generator("game-search/puct-tree-search")
def puzzle_tree(prng: Prng) -> dict:
    """A random tree of moves up to three deep with one to three moves at each position, random priors
    and scores, and up to 60 simulations."""
    nodes = [{"parent": -1, "move": "start", "prior": 1, "score": 0}]
    frontier = [(0, 0, "")]
    while frontier:
        node, depth, name = frontier.pop(0)
        if depth == 3 or (depth > 0 and prng.next_int(4) == 0):
            nodes[node]["score"] = prng.next_int(21) / 20
            continue
        for k in range(1 + prng.next_int(3)):
            move = name + "abc"[k]
            nodes.append({"parent": node, "move": move, "prior": prng.next_int(101) / 100, "score": 0})
            frontier.append((len(nodes) - 1, depth + 1, move))
    return {
        "nodes": nodes,
        "exploration": [0.0, 0.5, 1.5, 4.0][prng.next_int(4)],
        "simulations": 1 + prng.next_int(60),
        "shown": prng.next_int(6),
        "report_every": 1 + prng.next_int(10),
        "seed": prng.next_int(1_000_000),
    }


@generator("optimization/successive-halving")
def configurations(prng: Prng) -> dict:
    """One to 16 configurations with random final scores and speeds, noise that is sometimes zero, and
    any elimination rate, growth factor and budget."""
    count = 1 + prng.next_int(16)
    return {
        "configurations": [[prng.next_int(101), [0.05, 0.2, 0.5, 1.0][prng.next_int(4)]] for _ in range(count)],
        "noise": [0.0, 1.0, 5.0][prng.next_int(3)],
        "keep_percent": 10 + prng.next_int(85),
        "min_budget": 1 + prng.next_int(3),
        "growth": 2 + prng.next_int(2),
        "max_budget": 1 + prng.next_int(27),
        "seed": prng.next_int(1_000_000),
    }


@generator("optimization/bayesian-optimization")
def black_box(prng: Prng) -> dict:
    """One to three bumps (some of them dips), a grid of 5 to 25 candidates, one to three starting points
    and any of several length scales, jitters and exploration weights."""
    bumps = []
    for _ in range(1 + prng.next_int(3)):
        bumps.append([prng.next_int(101) / 100, (5 + prng.next_int(26)) / 100, (prng.next_int(26) - 10) / 10])
    grid = 5 + prng.next_int(21)
    candidates = list(range(grid))
    prng.shuffle(candidates)
    return {
        "plane": {"x_min": 0, "x_max": 1, "y_min": -1.0, "y_max": 2.0},
        "bumps": bumps,
        "grid": grid,
        "start_at": candidates[: 1 + prng.next_int(3)],
        "evaluations": 1 + prng.next_int(10),
        "length": [0.05, 0.1, 0.2, 0.4][prng.next_int(4)],
        "signal": [0.3, 0.5, 1.0][prng.next_int(3)],
        "jitter": [1e-6, 1e-4, 1e-2][prng.next_int(3)],
        "exploration": [0.0, 0.3, 1.0, 2.0, 3.0][prng.next_int(5)],
    }


@generator("developer-tools/dataflow-analysis")
def control_flow_graph(prng: Prng) -> dict:
    """One to six blocks joined by random jumps (loops and self-loops included, some blocks unreachable)
    and one to eight assignments to four variables scattered over them."""
    blocks = 1 + prng.next_int(6)
    edges = []
    for u in range(blocks):
        for v in range(blocks):
            if prng.next_int(100) < (40 if v == u + 1 else 12):
                edges.append([u, v])
    prng.shuffle(edges)
    definitions = []
    for _ in range(1 + prng.next_int(8)):
        variable = "wxyz"[prng.next_int(4)]
        definitions.append({"block": prng.next_int(blocks), "variable": variable,
                            "text": f"{variable} = {prng.next_int(10)}"})
    return {
        "cfg": {"directed": True, "nodes": [{"label": f"B{b + 1}"} for b in range(blocks)], "edges": edges},
        "definitions": definitions,
    }


def random_expression(prng: Prng, depth: int, scope: list[str]) -> list:
    """A random closed expression: every variable used is bound by an enclosing `fun`."""
    kind = prng.next_int(8)
    if depth == 0 or kind == 0:
        leaf = prng.next_int(4)
        if leaf == 0 and scope:
            return ["var", scope[prng.next_int(len(scope))]]
        if leaf == 1:
            return ["true"] if prng.next_int(2) == 0 else ["false"]
        if scope and prng.next_int(2) == 0:
            return ["var", scope[prng.next_int(len(scope))]]
        return ["int", prng.next_int(10)]
    if kind <= 2:
        name = "fghxyz"[prng.next_int(6)]
        return ["fun", name, random_expression(prng, depth - 1, scope + [name])]
    if kind <= 5:
        return ["app", random_expression(prng, depth - 1, scope), random_expression(prng, depth - 1, scope)]
    if kind == 6:
        return ["add", random_expression(prng, depth - 1, scope), random_expression(prng, depth - 1, scope)]
    return ["if", random_expression(prng, depth - 1, scope), random_expression(prng, depth - 1, scope),
            random_expression(prng, depth - 1, scope)]


def expression_text(expression: list) -> str:
    """An expression written out, fully bracketed."""
    kind = expression[0]
    if kind == "int":
        return str(expression[1])
    if kind == "var":
        return expression[1]
    if kind == "true" or kind == "false":
        return kind
    if kind == "fun":
        return f"(fun {expression[1]}. {expression_text(expression[2])})"
    if kind == "app":
        return f"({expression_text(expression[1])} {expression_text(expression[2])})"
    if kind == "add":
        return f"({expression_text(expression[1])} + {expression_text(expression[2])})"
    return (f"(if {expression_text(expression[1])} then {expression_text(expression[2])} "
            f"else {expression_text(expression[3])})")


@generator("developer-tools/type-inference")
def untyped_expression(prng: Prng) -> dict:
    """A random closed expression up to four levels deep over functions, application, +, if, numbers and
    booleans; most do not type."""
    expression = random_expression(prng, 1 + prng.next_int(4), [])
    return {"text": expression_text(expression), "expression": expression}
