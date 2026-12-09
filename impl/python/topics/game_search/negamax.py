"""Negamax with iterative deepening: alpha-beta search written once for both players, run deeper and deeper."""

from algoviz import TracedGrid, TracedNode, TracedNodes, Tracer

INFINITY = 1_000_000  # beyond any score in a tree


class Position:
    """A position in the game. `score` is from Max's point of view: the final score where the game
    ends, and elsewhere an estimate, used when the search has to stop there."""

    def __init__(self, view: TracedNode, score: int, max_to_move: bool) -> None:
        self.view = view  # the node on screen; it holds the position's value for the player to move
        self.score = score
        self.max_to_move = max_to_move
        self.moves: list[Position] = []  # the positions one move away, in input order
        self.order: list[int] = []  # the order in which to try the moves: the best of the last pass first
        self.best = -1  # the move found best by the last search of this position
        self.touched = False  # whether the last pass changed the node on screen


def build(spec: dict, max_to_move: bool, nodes: TracedNodes, parent: Position | None = None) -> Position:
    """Draw a position and everything below it. A node shows its value once searched, and 0 until then."""
    leaf = len(spec["moves"]) == 0
    position = Position(nodes.create(spec["score"] if leaf else 0), spec["score"], max_to_move)
    if parent is not None:
        parent.view.set_child(str(len(parent.moves)), position.view)
        parent.moves.append(position)
    position.view.note("Max" if max_to_move else "Min")
    for k, move in enumerate(spec["moves"]):
        build(move, not max_to_move, nodes, position)
        position.order.append(k)
    return position


def bound(value: int) -> str:
    if value >= INFINITY:
        return "+∞"
    if value <= -INFINITY:
        return "-∞"
    return str(value)


class Negamax:
    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.searched = 0  # positions looked at, over all passes

    def value(self, position: Position, depth: int, alpha: int, beta: int) -> int:
        """The value of a position for the player to move, looking `depth` moves ahead.

        Both players maximise their own value, and one player's gain is the other's loss, so a
        move is worth to the mover the negative of what the position after it is worth to the
        opponent. As in alpha-beta, the result is exact when it lies strictly between alpha and beta.
        """
        self.t.enter("negamax", depth=depth, alpha=bound(alpha), beta=bound(beta))
        position.view.mark("active")
        position.touched = True
        self.searched += 1
        sign = 1 if position.max_to_move else -1
        if not position.moves or depth == 0:
            value = sign * position.score  # the game is over, or the look-ahead is: use the score or the estimate
            position.view.value = value
            position.view.mark("visited" if not position.moves else "frontier")
            self.t.exit()
            return value

        value = -INFINITY
        for tried, k in enumerate(position.order):
            reply = -self.value(position.moves[k], depth - 1, -beta, -alpha)
            if reply > value:
                value = reply
                position.best = k
                position.view.value = value
            alpha = max(alpha, value)
            if alpha >= beta:
                if tried + 1 < len(position.order):
                    self.t.note(f"{bound(value)} ≥ beta {bound(beta)}: the opponent will not allow this. The other moves are pruned")
                    for rest in position.order[tried + 1 :]:
                        prune(position.moves[rest])
                break
        # Next time, try the best move first and the others in the order they had.
        position.order = [position.best] + [k for k in position.order if k != position.best]
        position.view.mark("visited")
        self.t.exit()
        return value


def prune(position: Position) -> None:
    """Rule out a position and everything below it in this pass."""
    position.view.mark("rejected")
    position.touched = True
    for move in position.moves:
        prune(move)


def reset(position: Position) -> None:
    """Clear what the last pass left on screen."""
    if position.touched:
        position.view.mark("idle")
        if position.moves:
            position.view.value = 0
        else:
            position.view.value = position.score
        position.touched = False
    for move in position.moves:
        reset(move)


def unordered(position: Position) -> None:
    """Forget what earlier passes learned about the order of moves."""
    position.order = list(range(len(position.moves)))
    for move in position.moves:
        unordered(move)


def best_line(root: Position, depth: int) -> list[int]:
    """The moves both players choose from the root on, as far as the last pass looked, marked as the answer."""
    line = []
    position = root
    position.view.mark("path")
    while position.moves and len(line) < depth:
        line.append(position.best)
        position = position.moves[position.best]
        position.view.mark("path")
    return line


def iterative_deepening(root: Position, max_depth: int, passes: TracedGrid, t: Tracer) -> tuple[int, int]:
    """Search to depth 1, then 2, and so on to `max_depth`. Each pass tries first the moves the last one found best.

    Returns the value of the root for Max and the number of positions the last pass looked at.
    """
    search = Negamax(t)
    value = 0
    cost = 0
    for depth in range(1, max_depth + 1):
        if depth > 1:
            reset(root)
            t.note("Search again, one move deeper. Every position tries the best move of the last pass first")
        t.set("depth limit", depth)
        before = search.searched
        value = search.value(root, depth, -INFINITY, INFINITY)
        cost = search.searched - before
        passes.set(depth - 1, 0, value)
        passes.set(depth - 1, 1, root.best + 1)
        passes.set(depth - 1, 2, cost)
    return value, cost


def solve(tree: dict, max_depth: int, t: Tracer) -> tuple[int, list[int], int, int]:
    """Search a game tree with Max to move at the root.

    Returns the value, the best line of play, and the number of positions the deepest pass looked
    at with move ordering from the earlier passes and without it.
    """
    nodes = t.nodes("tree", layout="tree")
    root = build(tree, True, nodes)
    passes = t.table("passes", [f"depth {d}" for d in range(1, max_depth + 1)], ["value", "move", "positions"])
    value, cost = iterative_deepening(root, max_depth, passes, t)
    line = best_line(root, max_depth)

    # The deepest pass once more, with every move list in input order, not recorded: what the ordering saved.
    t.pause()
    unordered(root)
    plain = Negamax(t)
    plain.value(root, max_depth, -INFINITY, INFINITY)
    t.resume()
    t.note(f"Max plays move {line[0] + 1} for {value}")
    if cost <= plain.searched:
        t.note(
            f"With the best moves of the earlier passes first, the depth {max_depth} pass looked at {cost} "
            f"positions; with the moves in input order it would have looked at {plain.searched}"
        )
    else:
        t.note(
            f"The depth {max_depth} pass looked at {cost} positions, more than the {plain.searched} it would "
            "have needed with the moves in input order: the shallower passes put a bad move first"
        )
    return value, line, cost, plain.searched


def run(input: dict, t: Tracer) -> None:
    solve(input["tree"], input["depth"], t)
