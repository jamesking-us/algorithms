"""Constraint satisfaction: colour a map by backtracking, pruning with forward checking or AC-3."""

from algoviz import TracedGraph, Tracer


class MapColouring:
    """Give every region one of the colours so that no two regions that share a border match."""

    def __init__(self, borders: TracedGraph, colours: int, mrv: bool, ac3: bool, t: Tracer) -> None:
        self.t = t
        self.borders = borders
        self.colours = colours  # how many colours there are; on screen they are numbered from 1
        self.mrv = mrv  # choose the region with the fewest colours left, not the first uncoloured one
        self.ac3 = ac3  # after each choice run AC-3, not just forward checking
        regions = borders.size()
        self.neighbours: list[list[int]] = [[] for _ in range(regions)]
        for u, v, _ in borders.edges():
            self.neighbours[u].append(v)
            self.neighbours[v].append(u)
        self.colour = [-1] * regions  # the colour given to each region, or -1
        # allowed[region][c]: can the region still take colour c, given the regions coloured so far?
        self.allowed = [[True] * colours for _ in range(regions)]
        self.domains = t.table(
            "domains",
            [borders.label(region) for region in range(regions)],
            [str(c + 1) for c in range(colours)],
        )
        self.backtracks = 0  # how many choices have been undone
        t.set("backtracks", 0)

    def solve(self) -> list[int]:
        """Return the colour of every region, or [] if the map cannot be coloured."""
        if self.assign():
            self.t.note("Every region has a colour, and no border has the same colour on both sides")
            return list(self.colour)
        self.t.note(f"Every choice has been tried: {self.colours} colours are not enough for this map")
        return []

    def assign(self) -> bool:
        """Colour one more region and then all the others. Return False if that cannot be done."""
        region = self.choose()
        if region == -1:
            return True  # every region has its colour
        self.t.enter("assign", region=self.borders.label(region))
        self.borders.mark_node(region, "active")
        for c in range(self.colours):
            if not self.allowed[region][c]:
                continue
            self.colour[region] = c
            self.domains.mark(region, c, "done")
            self.borders.set_value(region, c + 1)
            self.borders.mark_node(region, "done")
            removed: list[tuple[int, int]] = []  # the (region, colour) pairs this choice rules out
            if self.propagate(region, removed) and self.assign():
                self.t.exit()
                return True
            # Backtrack: give back what the choice ruled out, and rule the choice itself out.
            for other, colour in reversed(removed):
                self.allowed[other][colour] = True
                self.domains.mark(other, colour, "idle")
            self.colour[region] = -1
            self.domains.mark(region, c, "rejected")
            self.borders.set_value(region, None)
            self.borders.mark_node(region, "active")
            self.backtracks += 1
            self.t.set("backtracks", self.backtracks)
        for c in range(self.colours):
            if self.allowed[region][c]:
                self.domains.mark(region, c, "idle")  # the row is exhausted: wipe it before going back up
        self.borders.mark_node(region, "idle")
        self.t.exit()
        return False

    def choose(self) -> int:
        """The next region to colour, or -1 if none is left."""
        best = -1
        for region in range(len(self.colour)):
            if self.colour[region] != -1:
                continue
            if best == -1 or (self.mrv and self.count(region) < self.count(best)):
                best = region
        return best

    def count(self, region: int) -> int:
        """How many colours the region can still take."""
        return sum(1 for allowed in self.allowed[region] if allowed)

    def propagate(self, region: int, removed: list[tuple[int, int]]) -> bool:
        """Rule out what the region's new colour makes impossible. False if some region is left with no colour."""
        if self.ac3:
            return self.arc_consistency(region, removed)
        return self.forward_check(region, removed)

    def forward_check(self, region: int, removed: list[tuple[int, int]]) -> bool:
        """Take the region's colour away from its uncoloured neighbours."""
        c = self.colour[region]
        for other in self.neighbours[region]:
            if self.colour[other] != -1 or not self.allowed[other][c]:
                continue
            self.borders.inspect(region, other)
            if not self.remove(other, c, removed):
                return False
        return True

    def arc_consistency(self, region: int, removed: list[tuple[int, int]]) -> bool:
        """AC-3: keep taking away colours that a neighbour's only remaining colour rules out."""
        # An arc (x, y) waits to be checked: does every colour of x leave y something to take?
        queue = [(other, region) for other in self.neighbours[region] if self.colour[other] == -1]
        while queue:
            x, y = queue.pop(0)
            c = self.only_colour(y)
            if c == -1 or not self.allowed[x][c]:
                continue  # y has a choice, or x cannot be c anyway: the arc is consistent
            self.borders.inspect(y, x)
            if not self.remove(x, c, removed):
                return False
            if self.count(x) == 1:
                name = self.borders.label(x)
                last = self.only_colour(x) + 1
                self.t.note(f"{name} can only take colour {last} now: its other neighbours must check again")
            for z in self.neighbours[x]:
                if z != y and self.colour[z] == -1:
                    queue.append((z, x))  # x has fewer colours now: its other neighbours must look again
        return True

    def only_colour(self, region: int) -> int:
        """The one colour the region can have, or -1 if it still has a choice."""
        if self.colour[region] != -1:
            return self.colour[region]
        if self.count(region) != 1:
            return -1
        return self.allowed[region].index(True)

    def remove(self, region: int, c: int, removed: list[tuple[int, int]]) -> bool:
        """Rule colour c out for a region. Return False if that leaves it with no colour at all."""
        self.allowed[region][c] = False
        self.domains.mark(region, c, "rejected")
        removed.append((region, c))
        if self.count(region) > 0:
            return True
        self.t.note(f"{self.borders.label(region)} has no colour left: this choice cannot be completed")
        return False


def run(input: dict, t: Tracer) -> None:
    borders = t.graph("map", input["map"])
    MapColouring(borders, input["colours"], input["mrv"], input["ac3"], t).solve()
