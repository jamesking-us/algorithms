"""A sparse set: a set of small integers kept in two arrays that need no initialising, with
constant-time insert, remove, membership test and clear."""

from algoviz import Prng, Tracer


class SparseSet:
    """A set of integers from 0 to universe - 1.

    `dense[0..n-1]` lists the members in no particular order, and `sparse[x]` says where x
    is in `dense`. Neither array is ever cleared: x is a member exactly when the two agree,
    sparse[x] < n and dense[sparse[x]] == x, whatever else the arrays hold.
    """

    def __init__(self, t: Tracer, universe: int, prng: Prng) -> None:
        self.t = t
        # Fresh memory holds whatever was there before: stand-in garbage from the generator.
        dense = [prng.next_int(universe) for _ in range(universe)]
        sparse = [prng.next_int(universe) for _ in range(universe)]
        self.dense = t.array("dense", dense)
        self.sparse = t.array("sparse", sparse)
        self.n = 0
        self.dense.extent(self.n, universe)
        t.set("n", self.n)

    def _find(self, x: int) -> int:
        """Where x is in dense, or -1. The cross-check that makes garbage harmless."""
        self.sparse.pointer("x", x)
        i = self.sparse.get(x)
        if i >= self.n:
            self.t.set("check", f"sparse[{x}] = {i}, not below n = {self.n}: not a member")
            return -1
        self.dense.pointer("i", i)
        member = self.dense.get(i)
        if member != x:
            self.t.set("check", f"sparse[{x}] = {i} < {self.n}, but dense[{i}] = {member}, not {x}: not a member")
            return -1
        self.t.set("check", f"sparse[{x}] = {i} < {self.n} and dense[{i}] = {x}: a member")
        return i

    def _done(self) -> None:
        self.sparse.pointer("x", -1)
        self.dense.pointer("i", -1)

    def contains(self, x: int) -> bool:
        found = self._find(x)
        self._done()
        return found != -1

    def insert(self, x: int) -> bool:
        """Add x at the end of dense. Returns False if it was already a member."""
        if self._find(x) != -1:
            self._done()
            return False
        self.dense.set(self.n, x)
        self.sparse.set(x, self.n)
        self.n += 1
        self.dense.extent(self.n, self.dense.size())
        self.t.set("n", self.n)
        self._done()
        return True

    def remove(self, x: int) -> bool:
        """Move the last member into x's place in dense. Returns False if x was not a member."""
        i = self._find(x)
        if i == -1:
            self._done()
            return False
        last = self.dense.get(self.n - 1)
        self.dense.set(i, last)
        self.sparse.set(last, i)
        self.n -= 1
        self.dense.extent(self.n, self.dense.size())
        self.t.set("n", self.n)
        self._done()
        return True

    def clear(self) -> None:
        """Empty the set in one step: nothing is erased, n just goes back to 0."""
        self.n = 0
        self.dense.extent(self.n, self.dense.size())
        self.t.set("n", self.n)
        self.t.set("check", None)

    def members(self) -> list[int]:
        """The members in the order dense holds them: a walk over n entries, not the universe."""
        found = []
        for i in range(self.n):
            found.append(self.dense.get(i))
            self.t.set("members", " ".join(str(x) for x in found))
        return found

    def to_list(self) -> list[int]:
        """The members, untraced."""
        return [self.dense.peek(i) for i in range(self.n)]


def run(input: dict, t: Tracer) -> None:
    items = SparseSet(t, input["universe"], Prng(input["seed"]))
    for operation in input["operations"]:
        name = operation[0]
        if name == "insert":
            items.insert(operation[1])
        elif name == "remove":
            items.remove(operation[1])
        elif name == "contains":
            items.contains(operation[1])
        elif name == "clear":
            items.clear()
        elif name == "members":
            items.members()
