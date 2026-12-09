"""Alpha-beta pruning: minimax that stops looking at a position once it cannot change the answer."""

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


def count_leaves(position: Position) -> int:
    if not position.moves:
        return 1
    return sum(count_leaves(move) for move in position.moves)


def bound(value: int) -> str:
    """A bound as text. The infinities stand for 'no bound yet'."""
    if value >= INFINITY:
        return "+∞"
    if value <= -INFINITY:
        return "-∞"
    return str(value)


def window(alpha: int, beta: int) -> str:
    return f"α={bound(alpha)} β={bound(beta)}"


class AlphaBeta:
    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.leaves = 0  # how many leaf scores have been looked at

    def value(self, position: Position, maximizing: bool, alpha: int, beta: int) -> int:
        """The minimax value of a position, exact whenever it lies strictly between alpha and beta.

        Alpha is the score Max can already be sure of from the moves tried on the way down, and
        beta the score Min can be sure of. Outside that window only a bound is returned.
        """
        self.t.enter("alphabeta", turn="max" if maximizing else "min", alpha=bound(alpha), beta=bound(beta))
        position.view.mark("active")
        if not position.moves:
            value = position.view.value  # the game ends here, or the look-ahead does: the score is given
            self.leaves += 1
            self.t.set("leaves evaluated", self.leaves)
            position.view.mark("visited")
            self.t.exit()
            return value

        low, high = alpha, beta  # the window on arrival
        position.view.note(window(alpha, beta))
        value = -INFINITY if maximizing else INFINITY
        for k, move in enumerate(position.moves):
            reply = self.value(move, not maximizing, alpha, beta)
            if (reply > value) if maximizing else (reply < value):
                value = reply
                position.best = k
                position.view.value = value
            if maximizing and value > alpha:
                alpha = value
                position.view.note(window(alpha, beta))
            if not maximizing and value < beta:
                beta = value
                position.view.note(window(alpha, beta))
            if alpha >= beta:
                if k + 1 < len(position.moves):
                    other = "Min" if maximizing else "Max"
                    self.t.note(
                        f"beta {bound(beta)} ≤ alpha {bound(alpha)}: {other} already has a choice at least as good "
                        "higher up and will not let play come here. The moves not yet tried are pruned"
                    )
                    for rest in position.moves[k + 1 :]:
                        prune(rest)
                break

        # Inside the window the value is exact; at or beyond an edge it is only a bound.
        if value <= low:
            position.view.note(f"≤{value}")
        elif value >= high:
            position.view.note(f"≥{value}")
        else:
            position.view.note("")
        position.view.mark("visited")
        self.t.exit()
        return value


def prune(position: Position) -> None:
    """Rule out a position and everything below it: none of it will be looked at."""
    position.view.mark("rejected")
    for move in position.moves:
        prune(move)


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


def solve(tree, depth: int, t: Tracer) -> tuple[int, list[int], int]:
    """Evaluate a game tree with Max to move at the root.

    Returns its value, the best line of play and the number of leaves that had to be looked at.
    """
    nodes = t.nodes("tree", layout="tree")
    root = build(tree, depth, True, nodes)
    search = AlphaBeta(t)
    value = search.value(root, True, -INFINITY, INFINITY)
    line = best_line(root)
    total = count_leaves(root)
    t.note(
        f"Max should play move {line[0] + 1} for a score of {value}. Alpha-beta looked at {search.leaves} "
        f"of the {total} leaves; minimax looks at all {total} and gives the same answer"
    )
    return value, line, search.leaves


def run(input: dict, t: Tracer) -> None:
    solve(input["tree"], input["depth"], t)
