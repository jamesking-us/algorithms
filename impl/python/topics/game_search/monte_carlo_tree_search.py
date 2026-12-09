"""Monte Carlo tree search: choose a move by growing a tree of the moves tried so far, guided by random games."""

from algoviz import Prng, TracedNode, Tracer, fmath

PLAYERS = ["A", "B"]  # A moves first


class Position:
    """A node of the search tree: a pile of stones, and how the games played through it went."""

    def __init__(self, view: TracedNode, stones: int, mover: int, parent: "Position | None") -> None:
        self.view = view
        self.stones = stones
        self.mover = mover  # who made the move that led here: 0 for A, 1 for B
        self.parent = parent
        self.children: list[Position] = []  # children[k] is the position after taking k + 1 stones
        self.visits = 0  # the games that passed through this position
        self.wins = 0  # those of them that `mover` won


def square_root(x: float) -> float:
    """Newton's method for a fixed number of steps: only + - * and /, so every language gets the same digits."""
    if x <= 0.0:
        return 0.0
    root = max(1.0, x)
    for _ in range(24):
        root = 0.5 * (root + x / root)
    return root


class TreeSearch:
    """Search for the best first move in Nim: take 1 to `max_take` stones, whoever takes the last one wins."""

    def __init__(self, stones: int, max_take: int, exploration: float, prng: Prng, t: Tracer) -> None:
        self.max_take = max_take
        self.exploration = exploration
        self.prng = prng
        self.t = t
        self.tree = t.nodes("tree", layout="tree")
        self.root = Position(
            self.tree.create(stones), stones, 1, None
        )  # as if B had just moved: A is to move
        self.root.view.note("0/0")

    def score(self, child: Position) -> float:
        """UCB1: how well the move has done so far, plus a bonus that is large while it has been tried little."""
        assert child.parent is not None
        won = child.wins / child.visits
        bonus = square_root(fmath.log(child.parent.visits) / child.visits)
        return won + self.exploration * bonus

    def select(self) -> Position:
        """Walk down from the root by the best score until a position that still has a move to try, or the end."""
        position = self.root
        stones = position.view.value
        while stones > 0 and len(position.children) == min(self.max_take, stones):
            moves = len(position.children)
            best = position.children[0]
            best_score = 0.0
            for take in range(1, moves + 1):
                child = position.children[take - 1]
                score = self.score(child)
                self.t.set(f"score of taking {take}", score)
                if take == 1 or score > best_score:
                    best = child
                    best_score = score
            position = best
            stones = position.view.value
            for take in range(1, moves + 1):
                self.t.set(f"score of taking {take}", None)
        return position

    def expand(self, position: Position) -> Position:
        """Add the position after the first move not tried yet."""
        take = len(position.children) + 1
        stones = position.stones - take
        child = Position(self.tree.create(stones), stones, 1 - position.mover, position)
        position.children.append(child)
        position.view.set_child(str(take), child.view)
        return child

    def playout(self, position: Position) -> int:
        """Finish the game from a position with random moves. Returns the winner: 0 for A, 1 for B."""
        stones = position.stones
        player = position.mover
        if stones == 0:
            self.t.note(f"The game is over here: {PLAYERS[player]} took the last stone and wins")
            return player
        story = f"A random game from here ({stones} left):"
        while stones > 0:
            player = 1 - player
            take = 1 + self.prng.next_int(min(self.max_take, stones))
            stones -= take
            story += f" {PLAYERS[player]} takes {take}"
            story += "," if stones > 0 else " and wins"
        self.t.note(story)
        return player

    def back_up(self, position: Position | None, winner: int) -> None:
        """Count the game in every position from the new one back up to the root."""
        while position is not None:
            position.visits += 1
            if position.mover == winner:
                position.wins += 1
            position.view.note(f"{position.wins}/{position.visits}")
            position = position.parent

    def search(self, iterations: int, shown: int) -> int:
        """Run the four steps `iterations` times. Returns how many stones the most visited first move takes.

        The first `shown` iterations are recorded in full. After that the walk down the tree and
        the random game are not recorded, only the new node and the counts that change.
        """
        t = self.t
        for iteration in range(1, iterations + 1):
            t.set("iteration", iteration)
            if iteration > shown:
                t.pause()
            leaf = self.select()
            t.resume()  # a node must never be added unseen
            if leaf.stones > 0:
                leaf = self.expand(leaf)
            if iteration > shown:
                t.pause()
            winner = self.playout(leaf)
            t.resume()
            self.back_up(leaf, winner)
            if iteration == shown and iteration < iterations:
                t.note(
                    "Later iterations repeat these four steps. "
                    "From here on only the new node and the counts that change are shown"
                )

        best = self.root.children[0]
        for child in self.root.children:
            if child.visits > best.visits:
                best = child
        take = self.root.stones - best.stones
        self.root.view.mark("path")
        best.view.mark("path")
        t.note(
            f"The search chooses to take {take}: {best.visits} of the {iterations} games "
            f"started with that move, and A won {best.wins} of them"
        )
        return take


def run(input: dict, t: Tracer) -> None:
    search = TreeSearch(input["stones"], input["max_take"], input["exploration"], Prng(input["seed"]), t)
    search.search(input["iterations"], input["shown"])
