"""Bin packing: put items into as few bins of a fixed capacity as possible. Four quick rules (next fit, first
fit, best fit, first fit decreasing) against the lower bound and the true optimum, found by exhaustive search
on these small inputs."""

from algoviz import Tracer

RULES = ["next fit", "first fit", "best fit", "first fit decreasing"]


def choose_bin(rule: str, space: list[int], size: int) -> int:
    """The open bin the item goes into under the rule, or -1 to open a new bin. `space` is the room left in each."""
    if rule == "next fit":
        last = len(space) - 1
        return last if last >= 0 and space[last] >= size else -1  # only the newest bin is still open
    choice = -1
    for b in range(len(space)):
        if space[b] >= size:
            if rule != "best fit":
                return b  # first fit: the first bin with room
            if choice == -1 or space[b] < space[choice]:
                choice = b  # best fit: the bin with the least room that is still enough
    return choice


def largest_first(sizes: list[int]) -> list[int]:
    """The positions of the items, largest first, ties in input order (insertion sort)."""
    order = list(range(len(sizes)))
    for i in range(1, len(order)):
        k = i
        while k > 0 and sizes[order[k - 1]] < sizes[order[k]]:
            order[k - 1], order[k] = order[k], order[k - 1]
            k -= 1
    return order


def in_order(rule: str, sizes: list[int]) -> list[int]:
    """The sizes in the order the rule takes them: first fit decreasing sorts them first."""
    if rule == "first fit decreasing":
        return [sizes[i] for i in largest_first(sizes)]
    return list(sizes)


def pack(rule: str, sizes: list[int], capacity: int, view) -> int:
    """Place the items in order, by the rule. Returns the number of bins. `view`, if given, draws each step."""
    space: list[int] = []
    for i in range(len(sizes)):
        if view is not None:
            view.items.pointer("item", i)
        size = sizes[i] if view is None else view.items.get(i)
        b = choose_bin(rule, space, size)
        if b == -1:
            space.append(capacity)
            b = len(space) - 1
            if view is not None:
                view.open_bin(b)
        if view is not None:
            view.place(i, b, capacity - space[b], size)
        space[b] -= size
    if view is not None:
        view.items.pointer("item", -1)
    return len(space)


def fewest_bins(sizes: list[int], capacity: int) -> int:
    """The optimum, by trying every bin for every item, largest first, and cutting off branches that cannot win."""
    order = sorted(sizes, reverse=True)
    best = len(order)
    space: list[int] = []

    def place(i: int) -> None:
        nonlocal best
        if len(space) >= best:
            return
        if i == len(order):
            best = len(space)
            return
        for b in range(len(space)):
            if space[b] >= order[i]:
                space[b] -= order[i]
                place(i + 1)
                space[b] += order[i]
        space.append(capacity - order[i])
        place(i + 1)
        space.pop()

    place(0)
    return best


class View:
    """The bins drawn on a plane: an outline per bin and a shaded box per item, with its label."""

    def __init__(self, plane, capacity: int, labels: list[str]) -> None:
        self.plane = plane
        self.capacity = capacity
        self.labels = labels
        self.items = None
        self.opened = 0
        self.placed: list[str] = []
        self.points: list[int] = []

    def open_bin(self, b: int) -> None:
        c = float(self.capacity)
        self.plane.path(f"bin {b + 1}", [(b + 0.05, 0.0), (b + 0.95, 0.0), (b + 0.95, c), (b + 0.05, c)], True)
        self.opened += 1

    def place(self, i: int, b: int, level: int, size: int) -> None:
        name = self.labels[i]
        box = [(b + 0.15, level + 0.1), (b + 0.85, level + 0.1), (b + 0.85, level + size - 0.1), (b + 0.15, level + size - 0.1)]
        self.plane.path(name, box, True, "visited", True)
        self.points.append(self.plane.add(b + 0.5, level + size / 2, f"{name} {size}"))
        self.placed.append(name)

    def clear(self) -> None:
        """Empty every bin before the next rule runs."""
        self.plane.remove_all(self.points)
        for name in self.placed:
            self.plane.path(name, [])
        for b in range(self.opened):
            self.plane.path(f"bin {b + 1}", [])
        self.points = []
        self.placed = []
        self.opened = 0


def bin_packing(sizes: list[int], capacity: int, t: Tracer) -> list[int]:
    """Pack the items by each rule in turn and return the number of bins each one used."""
    n = len(sizes)
    labels = [chr(ord("a") + i) for i in range(n)]
    widest = max(pack(rule, in_order(rule, sizes), capacity, None) for rule in RULES)
    plane = t.plane("bins", {"x_min": 0, "x_max": widest, "y_min": 0, "y_max": capacity, "x_label": "bin",
                             "y_label": "space used"})
    table = t.table("bins used", RULES + ["lower bound", "optimum"], ["bins"])
    lower = (sum(sizes) + capacity - 1) // capacity
    table.set(4, 0, lower)
    t.note(f"Total size {sum(sizes)}, capacity {capacity}: no packing can use fewer than {lower} bins")
    view = View(plane, capacity, labels)
    view.items = t.labelled_array("items", sizes, labels)
    used = []
    for rule in RULES:
        if rule == "first fit decreasing":
            order = largest_first(sizes)
            view.labels = [labels[i] for i in order]
            view.items = t.labelled_array("items, largest first", [sizes[i] for i in order], view.labels)
            t.note("First fit decreasing: sort the items, largest first, then use first fit")
        if rule != RULES[0]:
            view.clear()
        t.set("rule", rule)
        count = pack(rule, [view.items.peek(i) for i in range(n)], capacity, view)
        table.set(len(used), 0, count)
        used.append(count)
    best = fewest_bins(sizes, capacity)
    table.set(5, 0, best)
    for row in range(4):
        table.mark(row, 0, "done" if used[row] == best else "rejected")
    t.note(f"Trying every placement finds {best} bins. Next fit used {used[0]}, first fit {used[1]}, best fit {used[2]}, "
           f"first fit decreasing {used[3]}")
    return used


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Optimal")
    t.legend("rejected", "More than optimal")
    bin_packing(input["items"], input["capacity"], t)
