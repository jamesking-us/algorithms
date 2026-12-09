"""Percolation: open the sites of an n-by-n grid in random order until open sites join the top to the bottom.

Union-find keeps track of which open sites are connected. Two extra elements, a virtual top
joined to every open site in the first row and a virtual bottom joined to every open site in the
last, turn "does any top site connect to any bottom site?" into one question: are the virtual
top and the virtual bottom in the same set?
"""

from algoviz import Prng, TracedGrid, Tracer


class UnionFind:
    """Disjoint sets over 0..count-1, with union by size and path compression."""

    def __init__(self, count: int) -> None:
        self.parent = list(range(count))
        self.size = [1] * count

    def find(self, x: int) -> int:
        root = x
        while self.parent[root] != root:
            root = self.parent[root]
        while x != root:  # path compression: point every node passed straight at the root
            above = self.parent[x]
            self.parent[x] = root
            x = above
        return root

    def union(self, a: int, b: int) -> None:
        root_a, root_b = self.find(a), self.find(b)
        if root_a == root_b:
            return
        if self.size[root_a] > self.size[root_b]:
            root_a, root_b = root_b, root_a
        self.parent[root_a] = root_b  # the smaller tree goes under the larger
        self.size[root_b] += self.size[root_a]


def neighbours(site: int, n: int) -> list[int]:
    """The sites above, right of, below and left of this one."""
    r, c = site // n, site % n
    steps = ((r - 1, c), (r, c + 1), (r + 1, c), (r, c - 1))
    return [nr * n + nc for nr, nc in steps if 0 <= nr < n and 0 <= nc < n]


def fill(grid: TracedGrid, n: int, is_open: list[bool], full: list[bool], site: int) -> None:
    """Water reaches `site`: let it run on into every open site joined to it that is not yet full."""
    stack = [site]
    full[site] = True
    while stack:
        here = stack.pop()
        grid.mark(here // n + 1, here % n, "visited")
        for other in neighbours(here, n):
            if is_open[other] and not full[other]:
                full[other] = True
                stack.append(other)


def percolate(grid: TracedGrid, t: Tracer, n: int, order: list[int]) -> int:
    """Open sites in the given order until the system percolates. Returns how many were opened.

    Site s is row s // n and column s % n of the n-by-n system, drawn one row lower on the grid:
    the grid's first and last rows are the virtual top and bottom.
    """
    top, bottom = n * n, n * n + 1
    sets = UnionFind(n * n + 2)
    is_open = [False] * (n * n)
    full = [False] * (n * n)
    for c in range(n):
        grid.mark(0, c, "visited")
        grid.mark(n + 1, c, "target")
    opened = 0
    for site in order:
        is_open[site] = True
        opened += 1
        grid.mark(site // n + 1, site % n, "frontier")
        t.set("open sites", opened)
        if site < n:
            sets.union(site, top)
        if site >= n * (n - 1):
            sets.union(site, bottom)
        for other in neighbours(site, n):
            if is_open[other]:
                sets.union(site, other)
        if sets.find(site) == sets.find(top):
            fill(grid, n, is_open, full, site)
        if sets.find(top) == sets.find(bottom):
            for c in range(n):
                grid.mark(n + 1, c, "visited")
            t.set("fraction open", opened / (n * n))
            t.note(f"The virtual top and bottom are in one set: the system percolates with {opened} of {n * n} sites open.")
            return opened
    return opened


def run(input: dict, t: Tracer) -> None:
    grid = t.grid("sites", input["grid"])
    n = grid.cols()
    order = list(range(n * n))
    Prng(input["seed"]).shuffle(order)
    percolate(grid, t, n, order)
