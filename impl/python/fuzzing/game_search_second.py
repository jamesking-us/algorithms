from algoviz import Prng

from . import generator


def chance_tree(prng: Prng, levels: list[str], depth: int = 0):
    """Nested lists as deep as `levels`, with one to three moves or outcomes at every position."""
    if depth == len(levels):
        return prng.next_int(21) - 5
    return [chance_tree(prng, levels, depth + 1) for _ in range(1 + prng.next_int(3))]


@generator("game-search/expectimax")
def expectimax_tree(prng: Prng) -> dict:
    """Max at the root, then any mix of chance, min and max levels, up to three deep."""
    levels = ["max"]
    for _ in range(prng.next_int(3)):
        levels.append(["chance", "min", "max"][prng.next_int(3)])
    if len(levels) > 1 and "chance" not in levels:
        levels[1] = "chance"
    return {"levels": levels, "tree": chance_tree(prng, levels)}


def scored_tree(prng: Prng, depth: int, spread: int, root: bool = False) -> dict:
    """A position with an estimate and up to three moves; a game may end before `depth`, but not at the root."""
    score = prng.next_int(spread) - spread // 3
    if depth == 0 or (not root and prng.next_int(6) == 0):
        return {"score": score, "moves": []}
    return {"score": score, "moves": [scored_tree(prng, depth - 1, spread) for _ in range(1 + prng.next_int(3))]}


@generator("game-search/negamax")
def negamax_tree(prng: Prng) -> dict:
    """A small tree with estimates everywhere. A narrow range of scores makes ties."""
    depth = 1 + prng.next_int(4)
    spread = 4 if prng.next_int(3) == 0 else 30
    return {"depth": depth, "tree": scored_tree(prng, depth, spread, root=True)}


@generator("game-search/beam-search")
def beam_map(prng: Prng) -> dict:
    """A random map of up to ten places with small estimates, any width, and a goal that may be unreachable."""
    count = 2 + prng.next_int(9)
    nodes = [{"label": chr(ord("A") + i), "x": prng.next_double(), "y": prng.next_double()} for i in range(count)]
    edges = []
    joined = set()
    for _ in range(2 * count):
        u, v = prng.next_int(count), prng.next_int(count)
        if u != v and (u, v) not in joined and (v, u) not in joined:
            joined.add((u, v))
            edges.append([u, v])
    start = prng.next_int(count)
    goal = prng.next_int(count)
    guess = [prng.next_int(8) for _ in range(count)]
    return {
        "width": 1 + prng.next_int(3),
        "start": start,
        "goal": goal,
        "guess": guess,
        "map": {"directed": prng.next_int(4) == 0, "nodes": nodes, "edges": edges},
    }


def grid_world(prng: Prng) -> dict:
    """A small walled map with a start, a goal and a pit on three different open cells."""
    rows, cols = 1 + prng.next_int(4), 3 + prng.next_int(4)
    cells = [["#" if prng.next_int(4) == 0 else "." for _ in range(cols)] for _ in range(rows)]
    places = list(range(rows * cols))
    prng.shuffle(places)
    start, goal, pit = ([place // cols, place % cols] for place in places[:3])
    for r, c in (start, goal, pit):
        cells[r][c] = "."
    return {"world": {"cells": ["".join(row) for row in cells]}, "start": start, "goal": goal, "pit": pit}


@generator("game-search/policy-iteration")
def policy_world(prng: Prng) -> dict:
    """A grid world with free, cheap, costly or paid steps, any first arrow, with and without a discount."""
    world = grid_world(prng)
    world["first_move"] = "↑→↓←"[prng.next_int(4)]
    world["step_reward"] = [0.0, -0.04, -0.3, 0.05][prng.next_int(4)]
    world["discount"] = [0.5, 0.9, 1.0][prng.next_int(3)]
    world["tolerance"] = 0.001
    world["max_sweeps"] = 1 + prng.next_int(30)
    return world


@generator("game-search/sarsa")
def cliff_world(prng: Prng) -> dict:
    """A small grid with a cliff along part of the bottom row, and a learner that may be careful or hasty."""
    rows, cols = 2 + prng.next_int(3), 3 + prng.next_int(5)
    cliff = [[rows - 1, c] for c in range(1, cols - 1) if prng.next_int(4) != 0]
    return {
        "world": {"cells": ["." * cols for _ in range(rows)]},
        "start": [rows - 1, 0],
        "goal": [rows - 1, cols - 1],
        "cliff": cliff,
        "discount": [0.9, 1.0][prng.next_int(2)],
        "learning_rate": [0.1, 0.2, 0.5, 1.0][prng.next_int(4)],
        "epsilon": [0.0, 0.1, 0.3][prng.next_int(3)],
        "episodes": 1 + prng.next_int(40),
        "max_steps": 1 + prng.next_int(300),
        "shown_steps": prng.next_int(15),
        "seed": prng.next_int(1000),
    }


@generator("game-search/multi-armed-bandit")
def arms(prng: Prng) -> dict:
    """Two to five arms with rates in hundredths, either strategy, short runs and long."""
    return {
        "arms": [prng.next_int(101) / 100 for _ in range(2 + prng.next_int(4))],
        "strategy": ["epsilon-greedy", "ucb1"][prng.next_int(2)],
        "epsilon": [0.0, 0.1, 0.3, 1.0][prng.next_int(4)],
        "pulls": 1 + prng.next_int(150),
        "shown_pulls": prng.next_int(15),
        "seed": prng.next_int(1000),
    }


@generator("game-search/dpll-sat-solver")
def formula(prng: Prng) -> dict:
    """Up to six variables and ten clauses of one to three distinct variables: often unsatisfiable."""
    variables = 1 + prng.next_int(6)
    clauses = []
    for _ in range(1 + prng.next_int(10)):
        chosen = list(range(1, variables + 1))
        prng.shuffle(chosen)
        size = 1 + prng.next_int(min(3, variables))
        clauses.append([v if prng.next_int(2) == 0 else -v for v in chosen[:size]])
    return {"variables": variables, "clauses": clauses}


@generator("game-search/forward-chaining")
def knowledge_base(prng: Prng) -> dict:
    """Up to eight symbols and ten rules of one to three premises, loops allowed, either method."""
    count = 2 + prng.next_int(7)
    names = [chr(ord("A") + i) for i in range(count)]
    symbols = [{"label": name, "x": prng.next_double(), "y": prng.next_double()} for name in names]
    rules = []
    for _ in range(1 + prng.next_int(10)):
        chosen = list(names)
        prng.shuffle(chosen)
        size = 1 + prng.next_int(min(3, count - 1))
        rules.append({"if": chosen[:size], "then": chosen[size], "x": prng.next_double(), "y": prng.next_double()})
    facts = [name for name in names if prng.next_int(3) == 0]
    return {
        "method": ["forward", "backward"][prng.next_int(2)],
        "symbols": symbols,
        "rules": rules,
        "facts": facts,
        "goal": names[prng.next_int(count)],
    }


@generator("game-search/eight-puzzle")
def scrambled_board(prng: Prng) -> dict:
    """A board a few random slides from home, or now and then one that cannot be solved."""
    tiles = [1, 2, 3, 4, 5, 6, 7, 8, 0]
    blank = 8
    for _ in range(prng.next_int(14)):
        move = prng.next_int(4)
        r, c = blank // 3 + [-1, 0, 1, 0][move], blank % 3 + [0, 1, 0, -1][move]
        if 0 <= r < 3 and 0 <= c < 3:
            tiles[blank], tiles[r * 3 + c] = tiles[r * 3 + c], 0
            blank = r * 3 + c
    if prng.next_int(6) == 0:
        a, b = (0, 1) if tiles[0] != 0 and tiles[1] != 0 else (3, 4)
        tiles[a], tiles[b] = tiles[b], tiles[a]
    return {
        "board": [tiles[0:3], tiles[3:6], tiles[6:9]],
        "heuristic": ["manhattan", "misplaced"][prng.next_int(2)],
    }
