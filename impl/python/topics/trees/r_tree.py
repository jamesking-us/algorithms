"""An R-tree: rectangles grouped into nodes of bounded size, each node holding the bounding box of its group, so that a search visits only nodes whose box meets the query."""

from algoviz import TracedNode, TracedPlane, Tracer

Rect = tuple[int, int, int, int]  # x_lo, y_lo, x_hi, y_hi


def area(r: Rect) -> int:
    return (r[2] - r[0]) * (r[3] - r[1])


def union(a: Rect, b: Rect) -> Rect:
    return min(a[0], b[0]), min(a[1], b[1]), max(a[2], b[2]), max(a[3], b[3])


def enlargement(box: Rect, r: Rect) -> int:
    """How much the box's area grows if it has to cover r as well."""
    return area(union(box, r)) - area(box)


def overlaps(a: Rect, b: Rect) -> bool:
    """Whether two rectangles share a point; touching edges count."""
    return a[0] <= b[2] and b[0] <= a[2] and a[1] <= b[3] and b[1] <= a[3]


def corners(r: Rect) -> list[tuple[float, float]]:
    return [(r[0], r[1]), (r[2], r[1]), (r[2], r[3]), (r[0], r[3])]


class Node:
    """A node of the R-tree: up to `capacity` entries, rectangles in a leaf and nodes above."""

    def __init__(self, number: int, leaf: bool, box: TracedNode) -> None:
        self.number = number
        self.name = f"N{number + 1}"
        self.leaf = leaf
        self.box = box  # how the node is drawn in the tree
        self.entries: list[int] = []  # rectangle numbers in a leaf, node numbers above
        self.parent: Node | None = None
        self.mbr: Rect = (0, 0, 0, 0)  # the bounding box of the entries


class RTree:
    """Guttman's R-tree with the quadratic split.

    A node holds at most `capacity` entries and, unless it is the root, at least
    `capacity // 2`. A new rectangle goes down to the leaf whose box grows least to take it.
    A node that overflows is split in two, and the split may climb to the root, which is how
    the tree grows taller: from the top, so that every leaf stays at the same depth.
    """

    def __init__(self, t: Tracer, plane: TracedPlane, capacity: int) -> None:
        self.t = t
        self.plane = plane
        self.capacity = capacity
        self.minimum = capacity // 2
        self.tree = t.nodes("tree", "tree")
        self.rects: list[Rect] = []
        self.items: list[TracedNode] = []  # each rectangle's box in the tree
        self.points: list[int] = []  # each rectangle's label in the plane
        self.nodes: list[Node] = []
        self.root = self._new_node(True)
        self.tree.pointer("root", self.root.box)
        self.marked: list[TracedNode] = []  # boxes the last operation marked
        self.found: list[int] = []  # rectangles the last search found
        self.skipped: list[Node] = []  # nodes the last search skipped
        t.legend("frontier", "Node box")

    def _new_node(self, leaf: bool) -> Node:
        number = len(self.nodes)
        node = Node(number, leaf, self.tree.create(number, f"N{number + 1}"))
        self.nodes.append(node)
        return node

    def _entry_rect(self, node: Node, entry: int) -> Rect:
        return self.rects[entry] if node.leaf else self.nodes[entry].mbr

    def _entry_box(self, node: Node, entry: int) -> TracedNode:
        return self.items[entry] if node.leaf else self.nodes[entry].box

    def _entry_name(self, node: Node, entry: int) -> str:
        return f"R{entry + 1}" if node.leaf else self.nodes[entry].name

    # -- insertion -------------------------------------------------------------------

    def insert(self, r: Rect) -> None:
        self._clear_marks()
        i = len(self.rects)
        self.rects.append(r)
        self.plane.path(f"R{i + 1}", corners(r), closed=True)
        self.points.append(self.plane.add((r[0] + r[2]) / 2, (r[1] + r[3]) / 2, f"R{i + 1}"))
        self.items.append(self.tree.create(i, f"R{i + 1}"))
        leaf = self._choose_leaf(r)
        leaf.entries.append(i)
        self._show(leaf)
        sibling = self._split(leaf) if len(leaf.entries) > self.capacity else None
        self._adjust(leaf, sibling)

    def _choose_leaf(self, r: Rect) -> Node:
        """From the root down, take the child whose box grows least; on a tie the smaller box, then the first."""
        node = self.root
        self._mark(node.box, "active")
        while not node.leaf:
            best = -1
            best_growth = 0
            best_area = 0
            growths = []
            for child in node.entries:
                mbr = self.nodes[child].mbr
                growth = enlargement(mbr, r)
                growths.append(f"{self.nodes[child].name} +{growth}")
                if best < 0 or growth < best_growth or (growth == best_growth and area(mbr) < best_area):
                    best = child
                    best_growth = growth
                    best_area = area(mbr)
            self.t.note(f"Choose a child of {node.name} by growth in area: {', '.join(growths)}")
            node = self.nodes[best]
            self._mark(node.box, "active")
        return node

    def _split(self, node: Node) -> Node:
        """Quadratic split: the two entries that would waste the most space together start two groups."""
        entries = node.entries
        seed_a, seed_b = -1, -1
        worst = 0
        for a in range(len(entries)):
            for b in range(a + 1, len(entries)):
                ra = self._entry_rect(node, entries[a])
                rb = self._entry_rect(node, entries[b])
                waste = area(union(ra, rb)) - area(ra) - area(rb)
                if seed_a < 0 or waste > worst:
                    seed_a, seed_b, worst = a, b, waste
        self.t.note(f"{node.name} has {len(entries)} entries, one too many: split it. "
                    f"{self._entry_name(node, entries[seed_a])} and {self._entry_name(node, entries[seed_b])} "
                    f"would waste the most area in one box ({worst}): they start the two groups")
        group_a = [entries[seed_a]]
        group_b = [entries[seed_b]]
        box_a = self._entry_rect(node, entries[seed_a])
        box_b = self._entry_rect(node, entries[seed_b])
        rest = [e for k, e in enumerate(entries) if k != seed_a and k != seed_b]
        while rest:
            # A group that needs every remaining entry to reach the minimum takes them all.
            if len(group_a) + len(rest) == self.minimum:
                group_a += rest
                for e in rest:
                    box_a = union(box_a, self._entry_rect(node, e))
                break
            if len(group_b) + len(rest) == self.minimum:
                group_b += rest
                for e in rest:
                    box_b = union(box_b, self._entry_rect(node, e))
                break
            # Next, the entry that cares most which group it joins.
            pick = 0
            best_gap = -1
            for k, e in enumerate(rest):
                gap = abs(enlargement(box_a, self._entry_rect(node, e)) - enlargement(box_b, self._entry_rect(node, e)))
                if gap > best_gap:
                    pick, best_gap = k, gap
            e = rest.pop(pick)
            r = self._entry_rect(node, e)
            grow_a = enlargement(box_a, r)
            grow_b = enlargement(box_b, r)
            if grow_a != grow_b:
                to_a = grow_a < grow_b  # the group whose box grows less
            elif area(box_a) != area(box_b):
                to_a = area(box_a) < area(box_b)  # then the smaller box
            else:
                to_a = len(group_a) <= len(group_b)  # then the smaller group
            if to_a:
                group_a.append(e)
                box_a = union(box_a, r)
            else:
                group_b.append(e)
                box_b = union(box_b, r)
        sibling = self._new_node(node.leaf)
        node.entries = group_a
        sibling.entries = group_b
        self._show(node)
        self._show(sibling)
        return sibling

    def _adjust(self, node: Node, sibling: Node | None) -> None:
        """Walk back up: each parent's box grows to cover its children, and takes in the sibling of a split."""
        while node is not self.root:
            parent = node.parent
            if sibling is not None:
                parent.entries.append(sibling.number)
            self._show(parent)
            sibling = self._split(parent) if len(parent.entries) > self.capacity else None
            node = parent
        if sibling is not None:
            # The root split: a new root above the two halves makes the tree one level taller.
            self.t.note("The root split: a new root holds the two halves, and every leaf is one level deeper")
            root = self._new_node(False)
            root.entries = [node.number, sibling.number]
            self.root = root
            self._show(root)
            self.tree.pointer("root", root.box)

    def _show(self, node: Node) -> None:
        """Recompute a node's box from its entries and redraw it, in the plane and in the tree."""
        box = self._entry_rect(node, node.entries[0])
        for e in node.entries[1:]:
            box = union(box, self._entry_rect(node, e))
        node.mbr = box
        if not node.leaf:
            for e in node.entries:
                self.nodes[e].parent = node
        self.plane.path(node.name, corners(box), closed=True, state="frontier")
        node.box.set_children([self._entry_box(node, e) for e in node.entries])

    # -- search ----------------------------------------------------------------------

    def search(self, q: Rect) -> list[int]:
        """Every rectangle that meets q: only nodes whose box meets q are opened."""
        self._clear_marks()
        self.t.note("Search: open only the nodes whose box meets the query")
        self.plane.path("query", corners(q), closed=True, state="target")
        found: list[int] = []
        self._mark(self.root.box, "active")
        self._search(self.root, q, found)
        self.found = found
        self.t.set("found", len(found))
        return found

    def _search(self, node: Node, q: Rect, found: list[int]) -> None:
        for e in node.entries:
            r = self._entry_rect(node, e)
            if not overlaps(r, q):
                self._mark(self._entry_box(node, e), "rejected")  # nothing inside this box can meet q
                if node.leaf:
                    self.plane.mark(self.points[e], "rejected")
                else:
                    self.skipped.append(self.nodes[e])
                    self.plane.path(self.nodes[e].name, corners(r), closed=True, state="rejected")
            elif node.leaf:
                self._mark(self.items[e], "path")
                self.plane.mark(self.points[e], "path")
                self.plane.path(f"R{e + 1}", corners(r), closed=True, state="path")
                found.append(e)
            else:
                self._mark(self.nodes[e].box, "active")
                self._search(self.nodes[e], q, found)

    def _mark(self, box: TracedNode, state: str) -> None:
        box.mark(state)
        self.marked.append(box)

    def _clear_marks(self) -> None:
        """Undo what the last operation marked, in the tree and in the plane."""
        for box in self.marked:
            box.mark("idle")
        self.marked = []
        if self.found or self.skipped:
            self.plane.mark_all(self.points, "idle")
        for e in self.found:
            self.plane.path(f"R{e + 1}", corners(self.rects[e]), closed=True)
        for node in self.skipped:
            self.plane.path(node.name, corners(node.mbr), closed=True, state="frontier")
        self.found = []
        self.skipped = []


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("plane", input["plane"])
    tree = RTree(t, plane, input["capacity"])
    for r in input["rectangles"]:
        tree.insert(tuple(r))
    for q in input["searches"]:
        tree.search(tuple(q))
