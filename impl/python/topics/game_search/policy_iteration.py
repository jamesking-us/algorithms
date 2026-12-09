"""Policy iteration: work out what a fixed plan is worth, improve the plan with that, and repeat until it holds."""

from algoviz import TracedGraph, Tracer

ARROWS = "↑→↓←"  # the four moves, in the order a cell's neighbours are listed
ROW_STEP = [-1, 0, 1, 0]
COL_STEP = [0, 1, 0, -1]


class GridWorld:
    """The open cells of a map as the states of a graph, with an arrow to each open cell next door."""

    def __init__(self, cells: list[str]) -> None:
        self.rows, self.cols = len(cells), len(cells[0])
        self.state = [[-1] * self.cols for _ in range(self.rows)]  # the state of each open cell
        self.row: list[int] = []
        self.col: list[int] = []
        for r in range(self.rows):
            for c in range(self.cols):
                if cells[r][c] != "#":
                    self.state[r][c] = len(self.row)
                    self.row.append(r)
                    self.col.append(c)

    def next_to(self, s: int, move: int) -> int:
        """The state one move away, or -1 if a wall or the edge is in the way."""
        r, c = self.row[s] + ROW_STEP[move], self.col[s] + COL_STEP[move]
        if r < 0 or r >= self.rows or c < 0 or c >= self.cols:
            return -1
        return self.state[r][c]

    def drawing(self, goal: int, pit: int) -> dict:
        """States where the cells are; the exits have no way out."""
        nodes = []
        edges = []
        for s in range(len(self.row)):
            x = (self.col[s] + 0.5) / self.cols
            y = (self.row[s] + 0.5) / self.rows
            nodes.append({"label": f"{self.row[s]},{self.col[s]}", "x": x, "y": y})
            if s != goal and s != pit:
                for move in range(4):
                    if self.next_to(s, move) != -1:
                        edges.append([s, self.next_to(s, move)])
        return {"directed": True, "nodes": nodes, "edges": edges}


class PolicyIteration:
    """Reaching the goal is worth +1 and falling into the pit -1, and either ends the game. Every
    other move earns the step reward and always succeeds. The policy is an arrow out of every cell."""

    def __init__(
        self, world: GridWorld, graph: TracedGraph, goal: int, pit: int, step_reward: float, discount: float, t: Tracer
    ) -> None:
        self.world, self.graph = world, graph
        self.goal, self.pit = goal, pit
        self.step_reward, self.discount = step_reward, discount
        self.t = t
        self.values = [0.0] * graph.size()
        self.values[goal] = 1.0
        self.values[pit] = -1.0
        self.policy = [-1] * graph.size()  # the state each state's arrow leads to; -1 at the exits

    def chooses(self, s: int) -> bool:
        """Whether the player has a move to choose in this state."""
        return s != self.goal and s != self.pit and self.policy[s] != -1

    def first_policy(self, first_move: int) -> None:
        """Every cell starts with the same move where it can make it, or the next one clockwise that it can."""
        for s in range(self.graph.size()):
            if s == self.goal or s == self.pit:
                continue
            for turn in range(4):
                target = self.world.next_to(s, (first_move + turn) % 4)
                if target != -1:
                    self.policy[s] = target
                    self.graph.mark_edge(s, target, "tree")
                    break

    def sweep(self) -> float:
        """One pass of the update V(s) = step reward + discount × V(where the arrow leads), in place."""
        largest = 0.0
        for s in range(self.graph.size()):
            if not self.chooses(s):
                continue
            self.graph.mark_node(s, "active")
            value = self.step_reward + self.discount * self.values[self.policy[s]]
            change = value - self.values[s]
            if change < 0:
                change = -change
            largest = max(largest, change)
            self.values[s] = value
            self.graph.set_value(s, value)
            self.graph.mark_node(s, "idle")
        return largest

    def evaluate(self, tolerance: float, max_sweeps: int, shown: bool) -> int:
        """Find what the current policy is worth from every cell by sweeping until the values settle.

        With `shown` the first sweep is recorded state by state; the rest only by their result.
        """
        before = list(self.values)
        if not shown:
            self.t.pause()
        sweeps = 0
        while True:
            change = self.sweep()
            sweeps += 1
            if sweeps == 1 and shown:
                self.t.note("Later sweeps repeat these steps until no value moves by more than the tolerance")
                self.t.pause()
            if change < tolerance or sweeps == max_sweeps:
                break
        self.t.resume()
        for s in range(self.graph.size()):
            if self.values[s] != before[s]:
                self.graph.set_value(s, self.values[s])  # what the unrecorded sweeps changed
        return sweeps

    def improve(self) -> int:
        """Point every arrow at the neighbour that is worth most, if it is better than where it points now."""
        changed = 0
        for s in range(self.graph.size()):
            if not self.chooses(s):
                continue
            self.graph.mark_node(s, "active")
            best = self.policy[s]
            best_worth = self.step_reward + self.discount * self.values[best]
            for target in self.graph.neighbors(s):
                worth = self.step_reward + self.discount * self.values[target]
                if worth > best_worth:  # only a strictly better move replaces the current one
                    best, best_worth = target, worth
            if best != self.policy[s]:
                self.graph.mark_edge(s, self.policy[s], "idle")
                self.graph.mark_edge(s, best, "tree")
                self.policy[s] = best
                changed += 1
            self.graph.mark_node(s, "idle")
        return changed

    def solve(self, first_move: int, tolerance: float, max_sweeps: int) -> int:
        """Alternate evaluation and improvement until no arrow changes. Returns the number of rounds."""
        t = self.t
        self.first_policy(first_move)
        rounds = 0
        while True:
            rounds += 1
            t.set("round", rounds)
            sweeps = self.evaluate(tolerance, max_sweeps, rounds == 1)
            if sweeps == max_sweeps:
                t.note(f"The values of this policy stopped at the limit of {max_sweeps} sweeps, still changing")
            else:
                t.note(f"The values of this policy settled after {sweeps} sweeps. Now improve it")
            changed = self.improve()
            if changed == 0:
                t.note(f"No arrow changed: the policy is optimal after {rounds} rounds")
                return rounds
            if changed == 1:
                t.note("1 arrow changed; work out what the new policy is worth")
            else:
                t.note(f"{changed} arrows changed; work out what the new policy is worth")

    def follow(self, start: int) -> list[int]:
        """Follow the arrows from the start until the game ends or a state comes round again."""
        path = [start]
        seen = [False] * self.graph.size()
        s = start
        self.graph.mark_node(s, "path")
        while self.chooses(s) and not seen[s]:
            seen[s] = True
            self.graph.mark_edge(s, self.policy[s], "path")
            s = self.policy[s]
            self.graph.mark_node(s, "path")
            path.append(s)
        if s == self.goal:
            self.t.note(f"From the start the policy reaches the goal in {len(path) - 1} steps")
        elif s == self.pit:
            self.t.note(f"From the start the policy walks into the pit after {len(path) - 1} steps: every other way costs more")
        else:
            self.t.note("From the start the policy goes round in a circle: nothing makes an exit worth reaching")
        return path


def run(input: dict, t: Tracer) -> None:
    t.legend("tree", "Policy")
    world = GridWorld(input["world"]["cells"])
    start = world.state[input["start"][0]][input["start"][1]]
    goal = world.state[input["goal"][0]][input["goal"][1]]
    pit = world.state[input["pit"][0]][input["pit"][1]]
    graph = t.graph("world", world.drawing(goal, pit))
    graph.set_value(goal, 1.0)
    graph.mark_node(goal, "target")
    graph.set_value(pit, -1.0)
    graph.mark_node(pit, "rejected")
    solver = PolicyIteration(world, graph, goal, pit, input["step_reward"], input["discount"], t)
    solver.solve(ARROWS.index(input["first_move"]), input["tolerance"], input["max_sweeps"])
    solver.follow(start)
