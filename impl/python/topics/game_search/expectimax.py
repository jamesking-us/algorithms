"""Expectimax: the value of a game tree in which some moves are made by chance, not by an opponent."""

from algoviz import TracedGraph, TracedGrid, Tracer

INFINITY = 1_000_000.0  # beyond any score in a tree


class GameTree:
    """The positions of a game tree, numbered in the order they are drawn: each parent before its children.

    `levels` says who moves at each depth: "max", "min" or "chance". Below the last level are the
    leaves, which hold the scores the game can end with.
    """

    def __init__(self, tree, levels: list[str]) -> None:
        self.kind: list[str] = []  # who moves at each position; "leaf" where the game ends
        self.score: list[int] = []  # the score at each leaf (0 elsewhere)
        self.moves: list[list[int]] = []  # the positions one move away, in input order
        self.x: list[float] = []  # where each position is drawn
        self.y: list[float] = []
        self.leaves = 0
        self.levels = levels
        self.add(tree, 0)

    def add(self, tree, depth: int) -> int:
        position = len(self.kind)
        self.kind.append("leaf" if depth == len(self.levels) else self.levels[depth])
        self.score.append(tree if depth == len(self.levels) else 0)
        self.moves.append([])
        self.x.append(0.0)
        self.y.append(0.08 + 0.84 * depth / len(self.levels))
        if depth == len(self.levels):
            self.x[position] = float(self.leaves)  # leaves side by side; rescaled once all are counted
            self.leaves += 1
            return position
        for subtree in tree:
            self.moves[position].append(self.add(subtree, depth + 1))
        # A parent sits midway over its first and last child.
        self.x[position] = (self.x[self.moves[position][0]] + self.x[self.moves[position][-1]]) / 2.0
        return position

    def drawing(self) -> dict:
        """The tree in the standard graph shape. Leaves are labelled with their scores, the others with who moves."""
        nodes = []
        edges = []
        for position in range(len(self.kind)):
            x = 0.05 + 0.9 * (self.x[position] + 0.5) / self.leaves
            label = str(self.score[position]) if self.kind[position] == "leaf" else self.kind[position]
            nodes.append({"label": label, "x": x, "y": self.y[position]})
            for move in self.moves[position]:
                edges.append([position, move])
        return {"directed": True, "nodes": nodes, "edges": edges}


def chance_label(outcomes: int) -> str:
    return f"1/{outcomes}"


def shown(value: float) -> str:
    """A value rounded to two decimals, without trailing zeros: 5.5, 4.33, 6."""
    hundredths = int(-value * 100.0 + 0.5) if value < 0 else int(value * 100.0 + 0.5)
    sign = "-" if value < 0 and hundredths > 0 else ""
    whole, rest = hundredths // 100, hundredths % 100
    if rest == 0:
        return f"{sign}{whole}"
    if rest % 10 == 0:
        return f"{sign}{whole}.{rest // 10}"
    return f"{sign}{whole}.{rest // 10}{rest % 10}"


class Expectimax:
    def __init__(self, game: GameTree, graph: TracedGraph, table: TracedGrid) -> None:
        self.game = game
        self.graph = graph
        self.table = table  # the value of each move at the root, filled in as it is found
        self.best = [-1] * len(game.kind)  # the move chosen at each max or min position

    def value(self, position: int) -> float:
        """The score expected from here when Max and Min choose their best moves and chance moves are fair dice."""
        game, graph = self.game, self.graph
        graph.mark_node(position, "active")
        kind = game.kind[position]
        if kind == "leaf":
            value = float(game.score[position])
        elif kind == "chance":
            total = 0.0
            for outcome in graph.neighbors(position):
                total += self.value(outcome)
            # Every outcome is equally likely, so the expected score is the average.
            value = total / len(game.moves[position])
        else:
            value = -INFINITY if kind == "max" else INFINITY
            for k, move in enumerate(graph.neighbors(position)):
                reply = self.value(move)
                if position == 0:
                    self.table.set_real(k, 0, reply)
                if (reply > value) if kind == "max" else (reply < value):
                    value = reply
                    self.best[position] = k
        if kind != "leaf":
            graph.set_value(position, value)
        graph.mark_node(position, "visited")
        return value


def worst_case(game: GameTree, position: int) -> float:
    """Minimax on the same tree: every chance move is assumed to go as badly for Max as it can."""
    kind = game.kind[position]
    if kind == "leaf":
        return float(game.score[position])
    value = INFINITY if kind != "max" else -INFINITY
    for move in game.moves[position]:
        reply = worst_case(game, move)
        if (reply > value) if kind == "max" else (reply < value):
            value = reply
    return value


def solve(tree, levels: list[str], t: Tracer) -> tuple[float, int, float, int]:
    """Evaluate the tree with Max to move at the root, by expectimax and, for comparison, by minimax.

    Returns the expectimax value and move, then the minimax value and move.
    """
    game = GameTree(tree, levels)
    graph = t.graph("tree", game.drawing())
    for position in range(len(game.kind)):
        if game.kind[position] == "chance":
            for outcome in game.moves[position]:
                graph.label_edge(position, outcome, chance_label(len(game.moves[position])))
    root_moves = game.moves[0]
    table = t.table("root moves", [f"move {k + 1}" for k in range(len(root_moves))], ["expectimax", "minimax"])

    search = Expectimax(game, graph, table)
    expected = search.value(0)
    choice = search.best[0]

    # The same tree under minimax: the chance outcomes are treated as an opponent's choices.
    cautious = 0
    sure = -INFINITY
    for k, move in enumerate(root_moves):
        guaranteed = worst_case(game, move)
        table.set_real(k, 1, guaranteed)
        if guaranteed > sure:
            sure = guaranteed
            cautious = k

    table.mark(choice, 0, "path")
    table.mark(cautious, 1, "path")
    graph.mark_node(0, "path")
    graph.mark_edge(0, root_moves[choice], "path")
    graph.mark_node(root_moves[choice], "path")
    if choice == cautious:
        t.note(
            f"Both agree on move {choice + 1}: it has the best average, {shown(expected)}, "
            f"and the best guaranteed score, {shown(sure)}"
        )
    else:
        t.note(
            f"Expectimax plays move {choice + 1} for an average of {shown(expected)}. Minimax, which "
            f"expects the worst from every roll, would play move {cautious + 1} for a sure {shown(sure)}"
        )
    return expected, choice, sure, cautious


def run(input: dict, t: Tracer) -> None:
    solve(input["tree"], input["levels"], t)
