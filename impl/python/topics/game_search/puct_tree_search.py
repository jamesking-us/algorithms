"""Tree search with a policy prior (PUCT): Monte Carlo tree search in which every move comes with a prior
probability, and the rule that picks which move to look at next weighs that prior against what the search
has found so far. The priors here are given in the input; in a real system a policy network supplies them."""

from algoviz import Prng, TracedNode, TracedNodes, Tracer


def square_root(x: float) -> float:
    """Newton's method, written out so that every language computes the same digits: start above the
    root and step down until the steps stop getting smaller."""
    if x <= 0.0:
        return 0.0
    root = x if x > 1.0 else 1.0
    while True:
        closer = 0.5 * (root + x / root)
        if closer >= root:
            return root
        root = closer


def two_places(value: float) -> str:
    """A number between 0 and 1 to two decimal places."""
    hundredths = int(value * 100.0 + 0.5)
    return f"{hundredths // 100}.{hundredths // 10 % 10}{hundredths % 10}"


class Puzzle:
    """A puzzle as a tree of moves. Node 0 is the start. Every other node is the position after one more
    move and carries the prior probability of that move; a node with no moves is a finished line and
    carries its score, between 0 and 1."""

    def __init__(self, nodes: list[dict]) -> None:
        self.parent = [node["parent"] for node in nodes]
        self.name = [node["move"] for node in nodes]
        self.prior = [float(node["prior"]) for node in nodes]
        self.score = [float(node["score"]) for node in nodes]
        self.moves: list[list[int]] = [[] for _ in nodes]
        for node in range(1, len(nodes)):
            self.moves[self.parent[node]].append(node)

    def best_line(self, node: int) -> tuple[float, list[int]]:
        """The best score reachable from a node and the moves that reach it, by trying every line."""
        if not self.moves[node]:
            return self.score[node], []
        best_score = -1.0
        best: list[int] = []
        for move in self.moves[node]:
            score, line = self.best_line(move)
            if score > best_score:
                best_score = score
                best = [move] + line
        return best_score, best


class PuctSearch:
    """The search tree: for every position reached so far, how often it was visited and what the
    simulations through it scored in total."""

    def __init__(self, puzzle: Puzzle, exploration: float, prng: Prng, t: Tracer) -> None:
        self.puzzle = puzzle
        self.exploration = exploration
        self.prng = prng
        self.t = t
        count = len(puzzle.parent)
        self.visits = [0] * count
        self.total = [0.0] * count
        self.expanded = [False] * count
        self.changed = [False] * count  # visited since its note was last written
        self.tree: TracedNodes = t.nodes("tree", layout="tree")
        self.view: list[TracedNode | None] = [None] * count
        self.view[0] = self.tree.create(0, "start")

    def mean(self, node: int) -> float:
        """The average score of the simulations through a node; 0 for a node not visited yet."""
        return self.total[node] / self.visits[node] if self.visits[node] > 0 else 0.0

    def puct(self, node: int) -> float:
        """What the search knows about a move plus what it is still owed: the mean so far, and a bonus
        that is proportional to the prior and shrinks each time the move is visited."""
        parent = self.puzzle.parent[node]
        bonus = self.puzzle.prior[node] * square_root(float(self.visits[parent])) / (1 + self.visits[node])
        return self.mean(node) + self.exploration * bonus

    def select(self) -> list[int]:
        """Walk down from the start by the highest PUCT score until a position not expanded yet, or a
        finished line. Returns the positions passed through."""
        node = 0
        path = [0]
        while self.expanded[node] and self.puzzle.moves[node]:
            moves = self.puzzle.moves[node]
            best = moves[0]
            best_score = 0.0
            for move in moves:
                score = self.puct(move)
                self.t.set(f"PUCT of {self.puzzle.name[move]}", int(score * 100.0 + 0.5) / 100.0)
                if move == moves[0] or score > best_score:
                    best = move
                    best_score = score
            for move in moves:
                self.t.set(f"PUCT of {self.puzzle.name[move]}", None)
            node = best
            self.view[node].mark("active")
            path.append(node)
        return path

    def expand(self, node: int) -> None:
        """Add a child for every move from the position, each labelled with its prior."""
        moves = self.puzzle.moves[node]
        for k in range(len(moves)):
            move = moves[k]
            label = f"{self.puzzle.name[move]} {int(self.puzzle.prior[move] * 100.0 + 0.5)}%"
            self.view[move] = self.tree.create(0, label)
            self.view[node].set_child(str(k), self.view[move])
        self.expanded[node] = True

    def playout(self, node: int) -> float:
        """Finish the line from a position with random moves and return its score."""
        if not self.puzzle.moves[node]:
            self.t.note(f"{self.puzzle.name[node]} is a finished line: it scores "
                        f"{two_places(self.puzzle.score[node])}")
            return self.puzzle.score[node]
        story = f"A random playout from {self.puzzle.name[node]}:"
        while self.puzzle.moves[node]:
            moves = self.puzzle.moves[node]
            node = moves[self.prng.next_int(len(moves))]
            story += f" {self.puzzle.name[node]}"
        self.t.note(f"{story}, which scores {two_places(self.puzzle.score[node])}")
        return self.puzzle.score[node]

    def back_up(self, path: list[int], value: float) -> None:
        """Count the simulation, and add its score, in every position on the way down."""
        for node in path:
            self.visits[node] += 1
            self.total[node] += value
            self.changed[node] = True

    def write_notes(self) -> None:
        """Write visits and mean score beside every node that has been visited since the last time.
        A finished line scores the same every time, so only its visits are written."""
        for node in range(len(self.visits)):
            if self.changed[node]:
                self.changed[node] = False
                if self.puzzle.moves[node]:
                    self.view[node].note(f"{self.visits[node]}x {two_places(self.mean(node))}")
                else:
                    self.view[node].note(f"{self.visits[node]}x")

    def search(self, simulations: int, shown: int, report_every: int) -> int:
        """Run the simulations and return the first move visited most. The first `shown` are recorded in
        full; after that only new nodes are, and the counts are brought up to date every `report_every`."""
        t = self.t
        for simulation in range(1, simulations + 1):
            if simulation <= shown or simulation % report_every == 0 or simulation == simulations:
                t.set("simulation", simulation)
            if simulation > shown:
                t.pause()
            path = self.select()
            leaf = path[len(path) - 1]
            t.resume()  # a node must never be added unseen
            if self.puzzle.moves[leaf] and not self.expanded[leaf]:
                self.expand(leaf)
            if simulation > shown:
                t.pause()
            value = self.playout(leaf)
            t.resume()
            self.back_up(path, value)
            if simulation <= shown:
                for node in path:
                    if node != 0:
                        self.view[node].mark("idle")
            if simulation <= shown or simulation % report_every == 0 or simulation == simulations:
                self.write_notes()
            if simulation == shown and simulation < simulations:
                t.note("Later simulations repeat these steps. From here on only new nodes are shown as they "
                       f"appear, and the counts are brought up to date every {report_every} simulations")

        moves = self.puzzle.moves[0]
        chosen = moves[0]
        for move in moves:
            if self.visits[move] > self.visits[chosen]:
                chosen = move
        return chosen


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "The path of this simulation")
    t.legend("path", "Chosen move")
    t.legend("target", "Best line")
    puzzle = Puzzle(input["nodes"])
    search = PuctSearch(puzzle, input["exploration"], Prng(input["seed"]), t)
    chosen = search.search(input["simulations"], input["shown"], input["report_every"])
    search.view[chosen].mark("path")
    best_score, line = puzzle.best_line(0)
    for node in line:
        if search.view[node] is not None and node != chosen:
            search.view[node].mark("target")
    names = " ".join(puzzle.name[node] for node in line)
    verdict = "The search found its first move" if line[0] == chosen else "The search chose a different first move"
    t.note(f"The search chooses {puzzle.name[chosen]}, visited {search.visits[chosen]} times in "
           f"{input['simulations']} simulations. Trying every line shows the best is {names}, which scores "
           f"{two_places(best_score)}. {verdict}")
