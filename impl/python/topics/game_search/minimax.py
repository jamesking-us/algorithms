"""Minimax: the value of a game tree when one player maximises the score and the other minimises it."""

from algoviz import TracedNode, TracedNodes, Tracer

INFINITY = 1_000_000  # beyond any score in a tree


class Position:
    """A position in the game: a leaf with a score, or a choice between moves."""

    def __init__(self, view: TracedNode) -> None:
        self.view = view  # the node on screen; it holds the position's value once that is known
        self.moves: list[Position] = []  # the positions one move away, in input order
        self.best = -1  # the move the player whose turn it is should choose


def build(tree, depth: int, maximizing: bool, nodes: TracedNodes, parent: Position | None = None) -> Position:
    """Draw the positions described by nested lists `depth` levels deep, under `parent` if there is one."""
    leaf = depth == 0
    position = Position(nodes.create(tree if leaf else 0))
    if parent is not None:
        parent.view.set_child(str(len(parent.moves)), position.view)
        parent.moves.append(position)
    if not leaf:
        position.view.note("max" if maximizing else "min")
        for subtree in tree:
            build(subtree, depth - 1, not maximizing, nodes, position)
    return position


class Minimax:
    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.leaves = 0  # how many leaf scores have been looked at

    def value(self, position: Position, maximizing: bool) -> int:
        """The score the game ends with from here if both players always choose their best move."""
        self.t.enter("minimax", turn="max" if maximizing else "min")
        position.view.mark("active")
        if not position.moves:
            value = position.view.value  # the game ends here, or the look-ahead does: the score is given
            self.leaves += 1
            self.t.set("leaves evaluated", self.leaves)
        else:
            value = -INFINITY if maximizing else INFINITY
            for k, move in enumerate(position.moves):
                reply = self.value(move, not maximizing)
                if (reply > value) if maximizing else (reply < value):
                    value = reply
                    position.best = k
            position.view.value = value
        position.view.mark("visited")
        self.t.exit()
        return value


def best_line(root: Position) -> list[int]:
    """The moves both players choose from the root on, marked as the answer."""
    line = []
    position = root
    position.view.mark("path")
    while position.moves:
        line.append(position.best)
        position = position.moves[position.best]
        position.view.mark("path")
    return line


def solve(tree, depth: int, t: Tracer) -> tuple[int, list[int]]:
    """Evaluate a game tree with Max to move at the root. Returns its value and the best line of play."""
    nodes = t.nodes("tree", layout="tree")
    root = build(tree, depth, True, nodes)
    value = Minimax(t).value(root, True)
    line = best_line(root)
    t.note(f"Max should play move {line[0] + 1}: with best play on both sides the game ends at {value}")
    return value, line


def run(input: dict, t: Tracer) -> None:
    solve(input["tree"], input["depth"], t)
