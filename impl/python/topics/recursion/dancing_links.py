"""Dancing links: Knuth's Algorithm X for exact cover, on a sparse table of doubly linked nodes.

Each 1 in the table is a node linked to its neighbours left, right, up and down. Covering an item
unlinks the options that contain it; uncovering puts the same nodes back in reverse order, which
works because a removed node still remembers its neighbours.
"""

from algoviz import TracedGrid, Tracer


class DancingLinks:
    """Finds every set of options (rows) that together contain each item (column) exactly once.

    Node 0 is the root, nodes 1..m head the item columns, and the rest are the 1s of the table.
    The sizes table above the options shows how many options are still linked into each column.
    """

    def __init__(self, options: TracedGrid, sizes: TracedGrid, t: Tracer, names: list[str]) -> None:
        self.options = options
        self.sizes = sizes
        self.t = t
        self.names = names  # what each option is called
        items = options.cols()
        self.left: list[int] = []
        self.right: list[int] = []
        self.up: list[int] = []
        self.down: list[int] = []
        self.column: list[int] = []  # the header of the node's column
        self.row: list[int] = []  # the option the node belongs to (-1 for the root and headers)
        self.size = [0] * (items + 1)  # how many options are still linked into each column
        for c in range(items + 1):
            # The root and the headers form one circular row; each header starts as an empty column.
            self.add_node(c, -1)
            self.left[c] = c - 1 if c > 0 else items
            self.right[c] = c + 1 if c < items else 0
        for r in range(options.rows()):
            first = -1  # the option's first node
            for item in range(items):
                if options.value(r, item) == 0:
                    continue
                c = item + 1
                node = self.add_node(c, r)
                if first < 0:
                    first = node
                else:
                    # Append the node at the end of its option's circular row ...
                    self.left[node] = self.left[first]
                    self.right[node] = first
                    self.right[self.left[first]] = node
                    self.left[first] = node
                # ... and at the bottom of its column.
                self.up[node] = self.up[c]
                self.down[node] = c
                self.down[self.up[c]] = node
                self.up[c] = node
                self.size[c] += 1
        for c in range(1, items + 1):
            sizes.set(0, c - 1, self.size[c])
        self.chosen: list[int] = []  # the options picked so far
        self.solutions: list[list[int]] = []

    def add_node(self, column: int, row: int) -> int:
        """A new node in this column and option, linked only to itself in all four directions."""
        node = len(self.left)
        self.left.append(node)
        self.right.append(node)
        self.up.append(node)
        self.down.append(node)
        self.column.append(column)
        self.row.append(row)
        return node

    def unlink(self, j: int) -> None:
        """Take node j out of its column. It keeps its own up and down links."""
        self.down[self.up[j]] = self.down[j]
        self.up[self.down[j]] = self.up[j]
        c = self.column[j]
        self.size[c] -= 1
        self.options.mark(self.row[j], c - 1, "rejected")
        self.sizes.set(0, c - 1, self.size[c])

    def relink(self, j: int) -> None:
        """Put node j back where it was, using the links it kept."""
        c = self.column[j]
        self.size[c] += 1
        self.sizes.set(0, c - 1, self.size[c])
        self.options.mark(self.row[j], c - 1, "idle")
        self.down[self.up[j]] = j
        self.up[self.down[j]] = j

    def cover(self, c: int) -> None:
        """Remove column c from the header row, and every option that contains c from the other columns."""
        self.sizes.mark(0, c - 1, "rejected")
        self.right[self.left[c]] = self.right[c]
        self.left[self.right[c]] = self.left[c]
        i = self.down[c]
        while i != c:
            self.options.mark(self.row[i], c - 1, "rejected")
            j = self.right[i]
            while j != i:
                self.unlink(j)
                j = self.right[j]
            i = self.down[i]

    def uncover(self, c: int) -> None:
        """Undo cover(c), visiting the nodes in exactly the opposite order."""
        i = self.up[c]
        while i != c:
            j = self.left[i]
            while j != i:
                self.relink(j)
                j = self.left[j]
            self.options.mark(self.row[i], c - 1, "idle")
            i = self.up[i]
        self.right[self.left[c]] = c
        self.left[self.right[c]] = c
        self.sizes.mark(0, c - 1, "idle")

    def mark_option(self, r: int, state: str) -> None:
        """Mark every cell of the option that node r belongs to."""
        j = r
        while True:
            self.options.mark(self.row[j], self.column[j] - 1, state)
            j = self.right[j]
            if j == r:
                break

    def search(self) -> None:
        """Algorithm X: cover the item with the fewest options left, then try each of those options in turn."""
        self.t.enter("search", depth=len(self.chosen))
        if self.right[0] == 0:
            # Every item is covered: the chosen options are an exact cover.
            self.solutions.append(sorted(self.chosen))
            self.t.set("solutions", len(self.solutions))
            self.t.set("cover", ", ".join(self.names[r] for r in sorted(self.chosen)))
            self.t.exit()
            return
        # Choose the column with the fewest options left: the leftmost of them on a tie.
        best = 0
        fewest = 0
        c = self.right[0]
        while c != 0:
            count = self.sizes.get(0, c - 1)
            if best == 0 or count < fewest:
                best = c
                fewest = count
            c = self.right[c]
        if fewest == 0:
            # No option left contains this item, so nothing below here can cover it.
            self.sizes.mark(0, best - 1, "active")
            self.sizes.mark(0, best - 1, "idle")
            self.t.exit()
            return
        self.cover(best)
        r = self.down[best]
        while r != best:
            self.chosen.append(self.row[r])
            self.mark_option(r, "path")
            j = self.right[r]
            while j != r:
                self.cover(self.column[j])
                j = self.right[j]
            self.search()
            j = self.left[r]
            while j != r:
                self.uncover(self.column[j])
                j = self.left[j]
            self.mark_option(r, "rejected")  # still out of play while column `best` is covered
            self.chosen.pop()
            r = self.down[r]
        self.uncover(best)
        self.t.exit()


def exact_covers(t: Tracer, options: TracedGrid, sizes: TracedGrid, names: list[str]) -> list[list[int]]:
    """Return every exact cover of the options table, each as a sorted list of row numbers."""
    links = DancingLinks(options, sizes, t, names)
    links.search()
    if not links.solutions:
        t.note("Every branch ended at an item that no option left could cover: there is no exact cover")
    return links.solutions


def run(input: dict, t: Tracer) -> None:
    sizes = t.table("sizes", ["size"], input["options"]["col_labels"])
    options = t.grid("options", input["options"])
    t.legend("path", "Chosen")
    t.legend("rejected", "Covered")
    t.legend("active", "No option left")
    exact_covers(t, options, sizes, input["options"]["row_labels"])
