"""Dependency resolution: choose one version of every package that is needed so that each range
written by a chosen version is met. Backtracking does it: take the next package something needs, try its
versions newest first, and go back when none fits. Conflict learning makes it bearable: at a dead end,
write down which earlier choices caused it. Those choices can never appear together in a solution, so
the search jumps straight back to one of them and never walks into the same dead end again."""

from algoviz import TracedGrid, Tracer


class Registry:
    """What can be installed: packages, their versions (newest first), and for each version the
    packages it needs, each with the lowest and highest version it accepts."""

    def __init__(self, packages: list[dict]) -> None:
        self.names = [package["name"] for package in packages]
        self.versions: list[list[int]] = []
        self.needs: list[list[list[tuple[int, int, int]]]] = []  # needs[p][i]: (package, lowest, highest)
        for package in packages:
            versions: list[int] = []
            needs: list[list[tuple[int, int, int]]] = []
            for release in package["versions"]:
                wants = [(self.names.index(need[0]), need[1], need[2]) for need in release["needs"]]
                at = 0  # keep the versions in falling order: an insertion sort
                while at < len(versions) and versions[at] > release["version"]:
                    at += 1
                versions.insert(at, release["version"])
                needs.insert(at, wants)
            self.versions.append(versions)
            self.needs.append(needs)

    def newest(self) -> int:
        return max(versions[0] for versions in self.versions)


class Resolver:
    def __init__(self, registry: Registry, learn: bool, table: TracedGrid, learned: TracedGrid | None,
                 t: Tracer) -> None:
        self.registry = registry
        self.learn = learn
        self.table = table
        self.learned = learned
        self.t = t
        self.chosen = [-1] * len(registry.names)  # for each package the place of its chosen version, or -1
        self.order: list[int] = []  # the packages in the order they were chosen
        self.conflicts: list[list[tuple[int, int]]] = []  # learned: choices that cannot all be made together
        self.used: list[int] = []  # how often each learned conflict has ruled a version out
        self.attempts = 0

    def column(self, package: int, i: int) -> int:
        """The column of the table that shows version number i of a package."""
        return self.registry.newest() - self.registry.versions[package][i]

    def version(self, package: int) -> int:
        return self.registry.versions[package][self.chosen[package]]

    def next_needed(self) -> tuple[int, int]:
        """The first package that a chosen version needs and that has no version chosen yet, and the
        package that needs it; (-1, -1) when every need is met. The first package of all is the root."""
        if not self.order:
            return 0, -1
        for q in self.order:
            for package, _, _ in self.registry.needs[q][self.chosen[q]]:
                if self.chosen[package] < 0:
                    return package, q
        return -1, -1

    def clash(self, p: int, i: int) -> int:
        """A chosen package whose range version i of package p breaks, or that breaks a range of
        that version; -1 if it fits with every choice made so far."""
        v = self.registry.versions[p][i]
        for q in self.order:
            for package, lowest, highest in self.registry.needs[q][self.chosen[q]]:
                if package == p and not lowest <= v <= highest:
                    return q
            for package, lowest, highest in self.registry.needs[p][i]:
                if package == q and not lowest <= self.version(q) <= highest:
                    return q
        return -1

    def ruled_out(self, p: int, i: int) -> int:
        """A learned conflict that choosing version i of package p would complete, or -1."""
        for k in range(len(self.conflicts)):
            if all((q == p and w == i) or (q != p and self.chosen[q] == w) for q, w in self.conflicts[k]):
                return k
        return -1

    def learn_conflict(self, blame: list[bool], p: int) -> None:
        """Record that the choices blamed leave package p without a version."""
        conflict = [(q, self.chosen[q]) for q in self.order if blame[q]]
        self.conflicts.append(conflict)
        self.used.append(0)
        text = " + ".join(self.registry.names[q] + " " + str(self.version(q)) for q, _ in conflict)
        if self.learned is not None:
            row = self.learned.add_row((text if text else "whatever is chosen") + ": no " + self.registry.names[p])
            self.learned.set(row, 0, 0)

    def solve(self) -> list[bool] | None:
        """Choose versions until nothing more is needed. Return None on success. On failure return
        the packages whose present choices are to blame: with those choices there is no solution."""
        p, wanted_by = self.next_needed()
        if p < 0:
            return None
        names = self.registry.names
        blame = [False] * len(names)
        if wanted_by >= 0:
            blame[wanted_by] = True
        for i in range(len(self.registry.versions[p])):
            q = self.clash(p, i)
            if q >= 0:
                blame[q] = True
                self.table.mark(p, self.column(p, i), "target")
                continue
            known = self.ruled_out(p, i) if self.learn else -1
            if known >= 0:
                for q, _ in self.conflicts[known]:
                    if q != p:
                        blame[q] = True
                self.table.mark(p, self.column(p, i), "visited")
                self.used[known] += 1
                if self.learned is not None:
                    self.learned.set(known, 0, self.used[known])
                continue
            self.chosen[p] = i
            self.order.append(p)
            self.attempts += 1
            self.t.set("versions tried", self.attempts)
            self.table.mark(p, self.column(p, i), "done")
            below = self.solve()
            if below is None:
                return None
            self.order.pop()
            self.chosen[p] = -1
            self.table.mark(p, self.column(p, i), "frontier")
            if self.learn and not below[p]:
                self.forget(p)
                return below  # the dead end did not depend on p at all: no other version of p can help
            for q in range(len(names)):
                if below[q] and q != p:
                    blame[q] = True
        self.forget(p)
        if self.learn:
            self.learn_conflict(blame, p)
        return blame

    def forget(self, p: int) -> None:
        """Going back past package p: what was found out about its versions held only for the
        choices made before it."""
        for i in range(len(self.registry.versions[p])):
            self.table.mark(p, self.column(p, i), "idle")


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Chosen")
    t.legend("target", "Clashes with a choice already made")
    t.legend("frontier", "Tried: led to a dead end")
    t.legend("visited", "Skipped: a learned conflict rules it out")
    registry = Registry(input["packages"])
    learn = input["learn"]
    newest = registry.newest()
    table = t.table("versions", registry.names, ["v" + str(newest - c) for c in range(newest)])
    for p in range(len(registry.names)):
        for v in registry.versions[p]:
            table.set(p, newest - v, v)
    learned = t.table("learned conflicts", [], ["times used"]) if learn else None
    resolver = Resolver(registry, learn, table, learned, t)
    t.set("versions tried", 0)
    failed = resolver.solve()
    names = registry.names
    if failed is None:
        picked = ", ".join(names[p] + " " + str(resolver.version(p)) for p in resolver.order)
        t.note(f"Solved after trying {resolver.attempts} versions: {picked}")
    elif learn:
        t.note(f"There is no solution, found after trying {resolver.attempts} versions. The learned conflicts, read "
               "from the top, are the explanation: each follows from the ranges and the lines above it")
    else:
        t.note(f"There is no solution, found after trying {resolver.attempts} versions")
