"""STRIPS planning in the blocks world. A state is the set of facts that are true, such as
on(A,B) or clear(C). An action applies when its preconditions are all true, and then deletes
some facts and adds others. A breadth-first search forward from the start state finds a shortest
sequence of actions after which every goal fact is true."""

from collections import deque

from algoviz import TracedGrid, TracedNode, Tracer

GOAL, STATE = 0, 1  # rows of the facts table
TRUE = "✓"


class Action:
    def __init__(self, name: str, pre: list[int], add: list[int], delete: list[int]) -> None:
        self.name = name
        self.pre, self.add, self.delete = pre, add, delete
        self.pre_mask = mask(pre)
        self.add_mask = mask(add)
        self.delete_mask = mask(delete)


def mask(facts: list[int]) -> int:
    """A set of facts as the bits of an integer."""
    bits = 0
    for f in facts:
        bits |= 1 << f
    return bits


class BlocksWorld:
    """The facts and actions of the blocks world for the given blocks, and a hand that holds one block."""

    def __init__(self, blocks: list[str]) -> None:
        self.blocks = blocks
        self.facts: list[str] = []
        for x in blocks:
            for y in blocks:
                if x != y:
                    self.facts.append(f"on({x},{y})")
        for kind in ("ontable", "clear", "holding"):
            for x in blocks:
                self.facts.append(f"{kind}({x})")
        self.facts.append("handempty")
        f = self.fact
        self.actions: list[Action] = []
        for x in blocks:
            self.actions.append(Action(f"pickup({x})", [f(f"clear({x})"), f(f"ontable({x})"), f("handempty")],
                                       [f(f"holding({x})")], [f(f"ontable({x})"), f(f"clear({x})"), f("handempty")]))
        for x in blocks:
            self.actions.append(Action(f"putdown({x})", [f(f"holding({x})")],
                                       [f(f"ontable({x})"), f(f"clear({x})"), f("handempty")], [f(f"holding({x})")]))
        for x in blocks:
            for y in blocks:
                if x != y:
                    self.actions.append(Action(f"stack({x},{y})", [f(f"holding({x})"), f(f"clear({y})")],
                                               [f(f"on({x},{y})"), f(f"clear({x})"), f("handempty")],
                                               [f(f"holding({x})"), f(f"clear({y})")]))
        for x in blocks:
            for y in blocks:
                if x != y:
                    self.actions.append(Action(f"unstack({x},{y})", [f(f"on({x},{y})"), f(f"clear({x})"), f("handempty")],
                                               [f(f"holding({x})"), f(f"clear({y})")],
                                               [f(f"on({x},{y})"), f(f"clear({x})"), f("handempty")]))

    def fact(self, name: str) -> int:
        return self.facts.index(name)

    def from_towers(self, towers: list[list[str]]) -> int:
        """The state of towers listed bottom to top, with the hand empty."""
        facts = [self.fact("handempty")]
        for tower in towers:
            facts.append(self.fact(f"ontable({tower[0]})"))
            for below, above in zip(tower, tower[1:]):
                facts.append(self.fact(f"on({above},{below})"))
            facts.append(self.fact(f"clear({tower[-1]})"))
        return mask(facts)

    def describe(self, state: int) -> str:
        """A state as its towers, bottom to top, and the block in the hand in brackets: "AC (B)"."""
        towers = []
        for x in self.blocks:
            if state >> self.fact(f"ontable({x})") & 1:
                tower = x
                top = x
                while True:
                    above = [y for y in self.blocks if y != top and state >> self.fact(f"on({y},{top})") & 1]
                    if not above:
                        break
                    top = above[0]
                    tower += top
                towers.append(tower)
        for x in self.blocks:
            if state >> self.fact(f"holding({x})") & 1:
                towers.append(f"({x})")
        return " ".join(towers)


class Planner:
    def __init__(self, world: BlocksWorld, t: Tracer) -> None:
        self.world = world
        self.t = t
        self.table = t.table("facts", ["goal", "state"], world.facts)
        self.tree = t.nodes("search", "tree")
        self.shown = 0  # the state the table's state row shows

    def show(self, state: int) -> None:
        """Make the state row show `state`, changing only the facts that differ."""
        for f in range(len(self.world.facts)):
            now, before = state >> f & 1, self.shown >> f & 1
            if now and not before:
                self.table.set_text(STATE, f, TRUE)
            elif before and not now:
                self.table.clear(STATE, f)
        self.shown = state

    def search(self, start: int, goal: int) -> list[Action] | None:
        """Breadth-first search from `start` to a state containing every fact of `goal`."""
        for f in range(len(self.world.facts)):
            if goal >> f & 1:
                self.table.set_text(GOAL, f, TRUE)
        root = self.tree.create(0, self.world.describe(start))
        self.tree.pointer("start", root)
        views: dict[int, TracedNode] = {start: root}
        came_from: dict[int, tuple[int, Action]] = {}
        frontier = deque([start])
        root.mark("frontier")
        expanded = 0
        while frontier:
            state = frontier.popleft()
            view = views[state]
            view.mark("active")
            self.show(state)
            expanded += 1
            self.t.set("expanded", expanded)
            if state & goal == goal:
                return self.plan(start, state, came_from, views)
            for action in self.world.actions:
                if state & action.pre_mask != action.pre_mask:
                    continue  # a precondition is false
                after = (state & ~action.delete_mask) | action.add_mask
                if after in views:
                    continue  # reached already, by a plan no longer than this one
                child = self.tree.create(len(views), self.world.describe(after))
                view.set_child(action.name, child)
                child.mark("frontier")
                views[after] = child
                came_from[after] = (state, action)
                frontier.append(after)
            view.mark("visited")
        self.t.note("Every reachable state has been expanded and none satisfies the goal: there is no plan")
        return None

    def plan(self, start: int, end: int, came_from: dict[int, tuple[int, Action]], views: dict[int, TracedNode]) -> list[Action]:
        """Follow the search tree back from the goal state, then carry the plan out from the start."""
        actions: list[Action] = []
        state = end
        while state != start:
            views[state].mark("path")
            state, action = came_from[state]
            actions.append(action)
        views[start].mark("path")
        actions.reverse()
        self.t.note(f"{self.world.describe(end)} satisfies the goal: a plan of {len(actions)} actions. Now carry it out")
        self.show(start)
        state = start
        for action in actions:
            self.t.set("action", action.name)
            for f in action.pre:
                self.table.get(STATE, f)  # every precondition holds
            for f in action.delete:
                self.table.clear(STATE, f)
            for f in action.add:
                self.table.set_text(STATE, f, TRUE)
            state = (state & ~action.delete_mask) | action.add_mask
        self.shown = state
        self.t.set("action", None)
        return actions


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "In the queue")
    t.legend("visited", "Expanded")
    t.legend("active", "Expanding")
    t.legend("path", "Plan")
    world = BlocksWorld(input["blocks"])
    goal = mask([world.fact(name) for name in input["goal"]])
    Planner(world, t).search(world.from_towers(input["start"]), goal)
