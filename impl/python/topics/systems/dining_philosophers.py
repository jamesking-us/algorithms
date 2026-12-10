"""Dining philosophers: n philosophers sit at a round table with a fork between each pair, and a
philosopher needs both neighbouring forks to eat. If each picks up the left fork and then waits
for the right one, all of them can end up holding one fork and waiting for ever: a deadlock.
Two fixes: take the lower-numbered fork first (resource ordering), or have a waiter who lets at
most n - 1 philosophers sit down at once. A seeded scheduler runs one philosopher's step at a time."""

from algoviz import Prng, TracedGraph, Tracer

THINKING, HUNGRY, HAS_FIRST, EATING, DONE = range(5)
MAX_STEPS = 300  # the scheduler stops here even if some philosopher has not finished


class Table:
    """Philosopher i is node i of the graph and fork j is node n + j. Fork i lies on philosopher
    i's left and fork i + 1 (mod n) on the right."""

    def __init__(self, g: TracedGraph, strategy: str, meals: int, seed: int, t: Tracer) -> None:
        self.g = g
        self.n = g.size() // 2
        self.strategy = strategy
        self.meals = meals
        self.prng = Prng(seed)
        self.t = t
        self.at = [THINKING] * self.n
        self.eaten = [0] * self.n
        self.holder = [-1] * self.n  # who holds each fork, -1 if it is on the table
        self.seated = 0  # for the waiter: how many philosophers are at the table
        for i in range(self.n):
            g.set_value(i, 0)

    def forks(self, i: int) -> tuple[int, int]:
        """The fork philosopher i picks up first, and the one second."""
        left, right = i, (i + 1) % self.n
        if self.strategy == "ordered" and right < left:
            return right, left  # always the lower-numbered fork first
        return left, right

    def wanted(self, i: int) -> int:
        """The fork philosopher i is waiting for, or -1."""
        first, second = self.forks(i)
        if self.at[i] == HUNGRY:
            return first
        if self.at[i] == HAS_FIRST:
            return second
        return -1

    def can_move(self, i: int) -> bool:
        if self.at[i] == DONE:
            return False
        if self.at[i] == THINKING:
            return self.strategy != "waiter" or self.seated < self.n - 1
        fork = self.wanted(i)
        return fork < 0 or self.holder[fork] < 0

    def step(self, i: int) -> None:
        """Philosopher i takes one step of: sit down hungry, pick up a fork, pick up the other,
        finish eating and put both down."""
        g, n = self.g, self.n
        first, second = self.forks(i)
        if self.at[i] == THINKING:
            if self.strategy == "waiter":
                self.seated += 1
                self.t.set("seated", self.seated)
            self.at[i] = HUNGRY
            g.mark_node(i, "frontier")
            g.mark_edge(i, n + first, "active")
        elif self.at[i] == HUNGRY:
            self.holder[first] = i
            g.mark_edge(i, n + first, "path")
            self.at[i] = HAS_FIRST
            g.mark_edge(i, n + second, "active")
        elif self.at[i] == HAS_FIRST:
            self.holder[second] = i
            g.mark_edge(i, n + second, "path")
            self.at[i] = EATING
            g.mark_node(i, "done")
        else:  # EATING: finish, and put both forks down
            self.holder[first] = -1
            self.holder[second] = -1
            g.mark_edge(i, n + first, "idle")
            g.mark_edge(i, n + second, "idle")
            self.eaten[i] += 1
            g.set_value(i, self.eaten[i])
            if self.strategy == "waiter":
                self.seated -= 1
                self.t.set("seated", self.seated)
            self.at[i] = DONE if self.eaten[i] == self.meals else THINKING
            g.mark_node(i, "visited" if self.at[i] == DONE else "idle")

    def dine(self) -> bool:
        """Run until everyone has eaten their meals. Return False if they deadlock."""
        for _ in range(MAX_STEPS):
            hungry = [i for i in range(self.n) if self.at[i] != DONE]
            if not hungry:
                self.t.note(f"Every philosopher has eaten {self.meals} times")
                return True
            ready = [i for i in hungry if self.can_move(i)]
            if not ready:
                self.deadlock(hungry)
                return False
            self.step(ready[self.prng.next_int(len(ready))])
        return True

    def deadlock(self, hungry: list[int]) -> None:
        """Nobody can move: mark the forks everyone is waiting for."""
        for i in hungry:
            fork = self.wanted(i)
            if fork >= 0:
                self.g.mark_edge(i, self.n + fork, "pivot")
        self.t.note("Deadlock: every philosopher holds one fork and waits for a fork another one holds")


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Hungry")
    t.legend("done", "Eating")
    t.legend("visited", "Finished")
    t.legend("active", "Reaching for")
    t.legend("path", "Holding")
    t.legend("pivot", "Waiting for ever")
    table = Table(t.graph("table", input["table"]), input["strategy"], input["meals"], input["seed"], t)
    table.dine()
