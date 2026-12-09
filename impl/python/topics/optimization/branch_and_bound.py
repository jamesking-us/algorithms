"""Branch and bound for the 0/1 knapsack: search the tree of take-or-skip choices, pruning every branch whose bound cannot beat the best packing found."""

from algoviz import TracedGrid, TracedNode, TracedNodes, Tracer


def by_value_per_weight(weights: list[int], values: list[int]) -> list[int]:
    """Item numbers, the most valuable per unit of weight first. Equal ratios keep their input order."""
    order = list(range(len(weights)))
    for i in range(1, len(order)):
        k = i
        # values[a] / weights[a] > values[b] / weights[b], compared without division
        while k > 0 and values[order[k]] * weights[order[k - 1]] > values[order[k - 1]] * weights[order[k]]:
            order[k], order[k - 1] = order[k - 1], order[k]
            k -= 1
    return order


class Knapsack:
    """Items already sorted by value per unit of weight, and the search over them."""

    def __init__(self, items: TracedGrid, nodes: TracedNodes, t: Tracer, labels: list[str],
                 weights: list[int], values: list[int], capacity: int) -> None:
        self.items = items
        self.nodes = nodes
        self.t = t
        self.labels = labels
        self.weights = weights
        self.values = values
        self.capacity = capacity
        self.best = 0  # the incumbent: the most valuable packing found so far (the empty one to begin with)
        self.taken: list[bool] = []  # the choices on the way down to the node being explored
        self.best_taken: list[bool] = []

    def bound(self, level: int, weight: int, value: int) -> int:
        """The fractional relaxation: fill the room left greedily and take a fraction of the first item that does not fit.

        No packing below this node can be worth more. Values are whole numbers, so the bound is rounded down.
        """
        room = self.capacity - weight
        total = value
        k = level
        while k < len(self.weights) and self.weights[k] <= room:
            room -= self.weights[k]
            total += self.values[k]
            k += 1
        if k < len(self.weights):
            total += self.values[k] * room // self.weights[k]
        return total

    def search(self, node: TracedNode, level: int, weight: int, value: int) -> None:
        """Explore the node that has decided the first `level` items, holding this weight and value."""
        node.mark("active")
        if value > self.best:
            # Every node is a packing that fits: the items taken so far.
            self.best = value
            self.best_taken = list(self.taken)
            self.t.set("best", self.best)
        if level == len(self.weights):
            node.mark("visited")
            return
        bound = self.bound(level, weight, value)
        node.note("≤" + str(bound))
        if bound == value:
            # No item below fits in the room left, so this node's packing is the best its branch holds.
            self.t.note("Nothing more fits below this node: its packing is complete")
            node.mark("visited")
            return
        if bound <= self.best:
            self.t.note(f"Bound {bound} cannot beat the best packing, {self.best}: prune")
            node.mark("rejected")
            return

        self.items.mark(level, 0, "active")
        label = self.labels[level]
        if weight + self.weights[level] <= self.capacity:
            take = self.nodes.create(value + self.values[level], f"+{label} {value + self.values[level]}")
            node.left = take
            self.taken.append(True)
            self.search(take, level + 1, weight + self.weights[level], value + self.values[level])
            self.taken.pop()
        else:
            # Taking the item would break the weight limit: that branch does not exist.
            heavy = self.nodes.create(value, f"+{label} over")
            node.left = heavy
            heavy.mark("rejected")
        skip = self.nodes.create(value, f"-{label} {value}")
        node.right = skip
        self.taken.append(False)
        self.search(skip, level + 1, weight, value)
        self.taken.pop()
        self.items.mark(level, 0, "idle")
        node.mark("visited")


def run(input: dict, t: Tracer) -> None:
    given = input["items"]
    capacity = input["capacity"]
    order = by_value_per_weight([item["weight"] for item in given], [item["value"] for item in given])
    labels = [given[k]["label"] for k in order]
    weights = [given[k]["weight"] for k in order]
    values = [given[k]["value"] for k in order]
    items = t.table("items", labels, ["weight", "value", "value per weight"])
    for r in range(len(order)):
        items.set(r, 0, weights[r])
        items.set(r, 1, values[r])
        items.set_real(r, 2, values[r] / weights[r])
    t.set("capacity", capacity)
    t.legend("rejected", "Pruned")
    t.legend("path", "Best packing")
    nodes = t.nodes("search tree", "tree")
    knapsack = Knapsack(items, nodes, t, labels, weights, values, capacity)
    t.set("best", 0)
    root = nodes.create(0, "start 0")
    knapsack.search(root, 0, 0, 0)

    # The answer: the path from the root down to the node that set the final incumbent.
    node = root
    node.mark("path")
    for taken in knapsack.best_taken:
        node = node.left if taken else node.right
        node.mark("path")
    t.note(f"Best packing: value {knapsack.best}")
