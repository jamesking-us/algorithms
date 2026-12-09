"""A tournament tree (winner tree): merge k sorted runs by playing matches up a binary tree, and after each output replay only the matches on one path."""

from algoviz import TracedArray, Tracer

NOBODY = -1  # a node whose runs are all used up


def run_name(r: int) -> str:
    return "run " + chr(ord("A") + r)


class TournamentTree:
    """A winner tree over k sorted runs, stored as a binary heap is.

    Leaf r holds the head of run r: the smallest value of the run not yet output. Every inner
    node holds the winner of the match between its two children, the smaller value, so the root
    holds the smallest head of all. The number of leaves is k rounded up to a power of two;
    the extra leaves hold runs that are empty from the start.
    """

    def __init__(self, t: Tracer, runs: list[list[int]]) -> None:
        self.t = t
        self.k = len(runs)
        self.leaves = 1
        while self.leaves < self.k:
            self.leaves *= 2
        self.runs: list[TracedArray] = [t.array(run_name(r), runs[r]) for r in range(self.k)]
        self.cursor = [0] * self.k  # the position of each run's head
        self.tree = t.array("tree", [0] * (2 * self.leaves - 1), layout="heap")
        self.tree.range("heap", 0, 2 * self.leaves - 2)
        self.who = [NOBODY] * (2 * self.leaves - 1)  # which run each node's value came from
        self.total = sum(len(run) for run in runs)
        self.output = t.array("output", [0] * self.total)
        self.output.extent(0, self.total)
        self.marked: list[int] = []  # tree nodes the last replay marked

    def build(self) -> None:
        """Put each run's head in its leaf, then play every match from the bottom level up."""
        self.t.note("Each leaf takes the head of its run")
        for r in range(self.leaves):
            self._load_leaf(r)
        self.t.note("Play every match, from the last inner node back to the root: the smaller value wins")
        for node in range(self.leaves - 2, -1, -1):
            self._play(node)

    def merge(self) -> list[int]:
        """Output the root's value, take the next value from its run, and replay the matches on that leaf's path."""
        merged = []
        while self.who[0] != NOBODY:
            winner = self.who[0]
            value = self.tree.get(0)
            self.output.set(len(merged), value)
            merged.append(value)
            self.runs[winner].mark(self.cursor[winner], "done")
            self.cursor[winner] += 1
            self._clear_marks()
            self.t.set("winner", run_name(winner))
            leaf = self.leaves - 1 + winner
            self._load_leaf(winner)
            node = leaf
            while node > 0:  # only the matches on the path from this leaf can change
                node = (node - 1) // 2
                self._mark(node)
                self._play(node)
        self._clear_marks()
        self.t.note("Every run is used up: the merge is complete")
        return merged

    def _load_leaf(self, r: int) -> None:
        """Leaf r takes the head of run r, or is out of the game if the run is used up."""
        leaf = self.leaves - 1 + r
        if r < self.k and self.cursor[r] < self.runs[r].size():
            self.runs[r].pointer("head", self.cursor[r])
            head = self.runs[r].get(self.cursor[r])
            self.tree.set(leaf, head)
            self.who[leaf] = r
        else:
            if r < self.k:
                self.runs[r].pointer("head", -1)
            self.who[leaf] = NOBODY
            self.tree.set(leaf, 0)
            self.tree.mark(leaf, "rejected")

    def _play(self, node: int) -> None:
        """The match at an inner node: the smaller of its children's values goes up; on a tie the left one."""
        left = 2 * node + 1
        right = 2 * node + 2
        if self.who[left] == NOBODY and self.who[right] == NOBODY:
            self.who[node] = NOBODY
            self.tree.set(node, 0)
            self.tree.mark(node, "rejected")
            return
        if self.who[right] == NOBODY:
            winner = left  # a walkover: the right side has no runs left
        elif self.who[left] == NOBODY:
            winner = right
        elif self.tree.less(right, left):
            winner = right
        else:
            winner = left
        self.who[node] = self.who[winner]
        value = self.tree.get(winner)
        self.tree.set(node, value)

    def _mark(self, node: int) -> None:
        self.tree.mark(node, "active")
        self.marked.append(node)

    def _clear_marks(self) -> None:
        """Unmark the path the last replay walked, except nodes that are out of the game."""
        for node in self.marked:
            if self.who[node] != NOBODY:
                self.tree.mark(node, "idle")
        self.marked = []


def run(input: dict, t: Tracer) -> None:
    tree = TournamentTree(t, input["runs"])
    tree.build()
    tree.merge()
