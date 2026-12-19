"""Hierarchical task network planning in a small travel domain. The planner is given a task, not a
goal: travel(home, office). A compound task is decomposed by the first of its methods whose
precondition holds into subtasks, and those in turn, until only primitive actions remain; each action
is applied to the state when its preconditions hold. If a later task cannot be done, the planner
backtracks to the latest choice and tries that task's next method. For contrast, a breadth-first
search over the same primitive actions, with no methods to guide it, looks for any sequence that
reaches the destination."""

from collections import deque

from algoviz import TracedNode, Tracer

AT, CASH, TICKET = 0, 1, 2  # the columns of the state table
METHODS = ["by taxi", "on foot", "by train"]  # tried in this order


class Domain:
    def __init__(self, places: list[str], stations: list[str], distance: list[list[int]], walk_limit: int,
                 taxi_base: int, ticket_price: int) -> None:
        self.places = places
        self.stations = [places.index(s) for s in stations]
        self.distance = distance
        self.walk_limit = walk_limit
        self.taxi_base = taxi_base
        self.ticket_price = ticket_price

    def fare(self, a: int, b: int) -> int:
        return self.taxi_base + self.distance[a][b]

    def nearest_station(self, place: int) -> int:
        best = self.stations[0]
        for s in self.stations:
            if self.distance[place][s] < self.distance[place][best]:
                best = s
        return best

    def apply(self, action: tuple, state: tuple[int, int, bool]) -> tuple[int, int, bool] | None:
        """The state after a primitive action, or None if a precondition is false. A state is
        (where the traveller is, cash, whether a ticket is held)."""
        at, cash, ticket = state
        kind = action[0]
        if kind == "walk":
            a, b = action[1], action[2]
            if at != a or self.distance[a][b] > self.walk_limit:
                return None
            return b, cash, ticket
        if kind == "taxi":
            a, b = action[1], action[2]
            if at != a or cash < self.fare(a, b):
                return None
            return b, cash - self.fare(a, b), ticket
        if kind == "buy":
            s = action[1]
            if at != s or ticket or cash < self.ticket_price:
                return None
            return at, cash - self.ticket_price, True
        a, b = action[1], action[2]  # train
        if at != a or not ticket or a not in self.stations or b not in self.stations:
            return None
        return b, cash, False

    def name(self, task: tuple) -> str:
        if task[0] == "buy":
            return f"buy({self.places[task[1]]})"
        return f"{task[0]}({self.places[task[1]]},{self.places[task[2]]})"

    def method(self, m: int, task: tuple, state: tuple[int, int, bool]) -> list[tuple] | None:
        """The subtasks method m gives travel(x, y), or None if its precondition is false."""
        _, x, y = task
        at, cash, _ = state
        if m == 0:  # by taxi, if the fare can be paid
            return [("taxi", x, y)] if cash >= self.fare(x, y) else None
        if m == 1:  # on foot, if it is close enough
            return [("walk", x, y)] if self.distance[x][y] <= self.walk_limit else None
        sx, sy = self.nearest_station(x), self.nearest_station(y)  # by train, between different stations
        if sx == sy:
            return None
        subtasks = []
        if x != sx:
            subtasks.append(("travel", x, sx))
        subtasks += [("buy", sx), ("train", sx, sy)]
        if sy != y:
            subtasks.append(("travel", sy, y))
        return subtasks


class Entry:
    """A task in the decomposition tree: its node on screen and the entries built below it."""

    def __init__(self, node: TracedNode) -> None:
        self.node = node
        self.children: list["Entry"] = []


class Planner:
    def __init__(self, domain: Domain, t: Tracer) -> None:
        self.domain = domain
        self.t = t
        self.tree = t.nodes("decomposition", "tree")
        self.state_table = t.table("state", ["now"], ["at", "cash", "ticket"])
        self.plan = t.symbol_stack("plan")
        self.shown: tuple[int, int, bool] | None = None
        self.decompositions = 0
        self.root: Entry | None = None

    def show(self, state: tuple[int, int, bool]) -> None:
        """Make the state table show `state`, changing only the cells that differ."""
        at, cash, ticket = state
        if self.shown is None or self.shown[0] != at:
            self.state_table.set_text(0, AT, self.domain.places[at])
        if self.shown is None or self.shown[1] != cash:
            self.state_table.set(0, CASH, cash)
        if self.shown is None or self.shown[2] != ticket:
            self.state_table.set_text(0, TICKET, "yes" if ticket else "no")
        self.shown = state

    def count(self) -> None:
        self.decompositions += 1
        self.t.set("tasks expanded", self.decompositions)

    def reject(self, entry: Entry) -> None:
        """Mark an entry and everything below it as abandoned."""
        entry.node.mark("rejected")
        for child in entry.children:
            self.reject(child)

    def discard(self, entry: Entry) -> None:
        """Remove what an earlier, abandoned attempt built below a task that is tried again."""
        for child in entry.children:
            self.discard(child)
            self.tree.free(child.node)
        entry.children = []

    def add(self, parent: Entry, field: str, value: int, label: str) -> Entry:
        child = Entry(self.tree.create(value, label))
        parent.node.set_child(field, child.node)
        parent.children.append(child)
        return child

    def seek(self, state: tuple[int, int, bool], agenda: list[tuple[tuple, Entry]]) -> list[tuple] | None:
        """Plan the tasks on the agenda in order, from `state`. Return the actions, or None."""
        if not agenda:
            return []
        (task, entry), rest = agenda[0], agenda[1:]
        node = entry.node
        self.show(state)
        self.count()
        if task[0] != "travel":
            node.mark("active")
            after = self.domain.apply(task, state)
            if after is None:
                node.mark("rejected")
                self.t.note(f"{self.domain.name(task)} cannot be done: a precondition is false")
                return None
            self.plan.push(self.domain.name(task))
            node.mark("done")
            plan = self.seek(after, rest)
            if plan is None:
                self.plan.pop()
                self.show(state)
                return None
            return [task] + plan
        self.discard(entry)
        node.mark("active")
        for m in range(len(METHODS)):
            subtasks = self.domain.method(m, task, state)
            method = self.add(entry, f"m{m + 1}", m + 1, METHODS[m])
            if subtasks is None:
                method.node.mark("rejected")
                continue
            method.node.mark("frontier")
            children = []
            for k, subtask in enumerate(subtasks):
                children.append((subtask, self.add(method, f"s{k + 1}", k + 1, self.domain.name(subtask))))
            plan = self.seek(state, children + rest)
            if plan is not None:
                method.node.mark("done")
                node.mark("done")
                return plan
            self.reject(method)
            self.show(state)
            self.t.note(f"{self.domain.name(task)} {METHODS[m]} leads to a dead end: back up and try the next method")
        node.mark("rejected")
        if entry is not self.root:
            self.t.note(f"No method of {self.domain.name(task)} works from here: it fails, and so does the choice above it")
        return None


def flat_search(domain: Domain, start: tuple[int, int, bool], goal: int) -> tuple[int, int]:
    """Breadth-first search over the primitive actions alone. Return the number of states expanded
    and the length of the shortest plan (-1 if there is none)."""
    n = len(domain.places)
    actions = []
    for a in range(n):
        for b in range(n):
            if a != b:
                actions.append(("walk", a, b))
                actions.append(("taxi", a, b))
    for s in domain.stations:
        actions.append(("buy", s))
        for s2 in domain.stations:
            if s != s2:
                actions.append(("train", s, s2))
    depth = {start: 0}
    frontier = deque([start])
    expanded = 0
    while frontier:
        state = frontier.popleft()
        expanded += 1
        if state[0] == goal:
            return expanded, depth[state]
        for action in actions:
            after = domain.apply(action, state)
            if after is not None and after not in depth:
                depth[after] = depth[state] + 1
                frontier.append(after)
    return expanded, -1


def htn_plan(domain: Domain, start: int, goal: int, cash: int, t: Tracer) -> list[tuple] | None:
    """Plan travel(start, goal) with the methods, then compare with a flat search."""
    planner = Planner(domain, t)
    task = ("travel", start, goal)
    root = Entry(planner.tree.create(0, domain.name(task)))
    planner.root = root
    state = (start, cash, False)
    plan = planner.seek(state, [(task, root)])
    if plan is None:
        t.note(f"Every method has been tried: there is no way to do {domain.name(task)} with {cash} in cash")
    else:
        t.note(f"A plan of {len(plan)} actions, found by expanding {planner.decompositions} tasks")
    expanded, length = flat_search(domain, state, goal)
    t.set("flat search expanded", expanded)
    if length < 0:
        t.note(f"A breadth-first search over the primitive actions expands all {expanded} reachable states and "
               "also finds no plan")
    else:
        t.note(f"A breadth-first search over the primitive actions, with no methods, expands {expanded} states to "
               f"find a plan of {length} actions")
    return plan


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Expanding")
    t.legend("frontier", "Method chosen")
    t.legend("done", "Done")
    t.legend("rejected", "Failed")
    places = input["places"]
    domain = Domain(places, input["stations"], input["distance"], input["walk_limit"], input["taxi_base"],
                    input["ticket_price"])
    htn_plan(domain, places.index(input["start"]), places.index(input["goal"]), input["cash"], t)
