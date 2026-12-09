"""Optimal binary search tree: the search tree that makes the fewest comparisons when some keys are wanted more often."""

from algoviz import TracedNode, Tracer


class OptimalSearchTree:
    """The best search tree for keys in increasing order, where key k is searched for frequencies[k] times.

    The cost of a tree is the number of comparisons all those searches make together: a key at depth d,
    counting the root as depth 1, costs d comparisons each time it is looked up.
    """

    def __init__(self, keys: list[int], frequencies: list[int], t: Tracer) -> None:
        n = len(keys)
        self.keys = keys
        self.frequencies = frequencies
        self.t = t
        labels = [str(key) for key in keys]
        self.cost = t.table("cost", labels, labels)  # cost[i][j]: the best tree for keys i..j
        self.roots = t.table("root", labels, labels)  # the key at the root of that tree
        self.root = [[0] * n for _ in range(n)]  # the same root, as a position among the keys
        self.tree = t.nodes("tree", "tree")

    def fill(self) -> int:
        """Fill both tables, shortest ranges first, and return the cost of the best tree for all the keys."""
        n = len(self.keys)
        if n == 0:
            return 0
        before = [0] * (n + 1)  # before[k]: the frequencies of the first k keys added up
        for k in range(n):
            before[k + 1] = before[k] + self.frequencies[k]
            self.cost.set(k, k, self.frequencies[k])  # one key: it is the root, one comparison per search
            self.roots.set(k, k, self.keys[k])
            self.root[k][k] = k

        for length in range(2, n + 1):
            self.t.set("range length", length)
            for i in range(n - length + 1):
                j = i + length - 1
                best = -1
                for r in range(i, j + 1):  # try each key of the range as the root
                    left = self.cost.get(i, r - 1) if r > i else 0
                    right = self.cost.get(r + 1, j) if r < j else 0
                    if best == -1 or left + right < best:  # on a tie the smaller key stays
                        best = left + right
                        self.root[i][j] = r
                # Under a root, every key of the range is one level deeper: one more comparison per search.
                self.cost.set(i, j, best + before[j + 1] - before[i])
                self.roots.set(i, j, self.keys[self.root[i][j]])
        self.t.set("comparisons", self.cost.value(0, n - 1))
        return self.cost.value(0, n - 1)

    def grow(self, i: int, j: int, parent: TracedNode | None = None) -> None:
        """Hang the best tree for keys i..j under `parent`: its root first, then the two sides of the root."""
        if i > j:
            return
        r = self.root[i][j]
        self.roots.mark(i, j, "path")
        node = self.tree.create(self.keys[r])
        node.note("×" + str(self.frequencies[r]))
        if parent is None:
            self.tree.pointer("root", node)
        elif self.keys[r] < parent.peek():
            parent.left = node
        else:
            parent.right = node
        self.grow(i, r - 1, node)
        self.grow(r + 1, j, node)


def run(input: dict, t: Tracer) -> None:
    best = OptimalSearchTree(input["keys"], input["frequencies"], t)
    best.fill()
    best.grow(0, len(input["keys"]) - 1)
