"""Imitation learning: copy an expert instead of learning from reward. Behaviour cloning records what the
expert does in the states the expert visits and plays that back; a state the expert never showed gets a
default move. DAgger (dataset aggregation) then runs the learner itself, asks the expert what it would
have done in every state the learner reached, adds those answers to the table and repeats."""

from algoviz import Prng, TracedGrid, TracedPlot, Tracer

ARROWS = ["↑", "→", "↓", "←"]  # the four moves, in the order they are tried
ROW_STEP = [-1, 0, 1, 0]
COL_STEP = [0, 1, 0, -1]
DOWN = 2


class World:
    """A grid with a start and a goal. A move into a wall or off the grid leaves the agent where it is.
    The floor slopes: when the learner acts, with a fixed probability it slides one cell down instead
    of making its move. The expert's own demonstrations never slip."""

    def __init__(self, grid: TracedGrid, start: int, goal: int, slip: float, prng: Prng) -> None:
        self.grid = grid
        self.start, self.goal = start, goal
        self.slip = slip
        self.prng = prng
        # The expert knows the map: it heads for the goal by the shortest way from wherever it is.
        self.distance = [-1] * grid.size()
        self.distance[goal] = 0
        queue = [goal]
        head = 0
        while head < len(queue):  # breadth-first search outwards from the goal
            cell = queue[head]
            head += 1
            for move in range(4):
                beside = self.after(cell, move)
                if self.distance[beside] == -1:
                    self.distance[beside] = self.distance[cell] + 1
                    queue.append(beside)

    def after(self, cell: int, move: int) -> int:
        """The cell a move leads to: the same cell when a wall or the edge is in the way."""
        r, c = self.grid.row(cell) + ROW_STEP[move], self.grid.col(cell) + COL_STEP[move]
        if r < 0 or r >= self.grid.rows() or c < 0 or c >= self.grid.cols() or self.grid.is_wall(r, c):
            return cell
        return self.grid.cell(r, c)

    def expert_move(self, cell: int) -> int:
        """What the expert would do here: the first move that brings the goal one step closer."""
        for move in range(4):
            if self.distance[self.after(cell, move)] < self.distance[cell]:
                return move
        return 0  # only at the goal, or where the goal cannot be reached

    def slipped(self, move: int) -> int:
        """The move actually made when the learner intends `move`: now and then it slides down instead."""
        u = self.prng.next_double()
        return move if u >= self.slip else DOWN


class Learner:
    """A table from cells to moves, filled in only where the expert has been asked. Everywhere else the
    learner plays the default: the move that is the answer in the largest number of labelled cells."""

    def __init__(self, world: World, view: TracedGrid, t: Tracer) -> None:
        self.world = world
        self.view = view
        self.t = t
        self.label = [-1] * world.grid.size()  # the expert's move for each cell it has labelled
        self.default = 0
        self.queries = 0  # how many times the expert has been asked
        self.shown = [-1] * world.grid.size()

    def move(self, cell: int) -> int:
        return self.label[cell] if self.label[cell] != -1 else self.default

    def ask_expert(self, cell: int) -> None:
        """Add the expert's answer for one cell to the table."""
        self.queries += 1
        if self.label[cell] == -1:
            self.label[cell] = self.world.expert_move(cell)
            self.view.mark_cell(cell, "done")

    def fit(self) -> None:
        """Retrain: work out the default move again and bring the picture up to date."""
        counts = [0, 0, 0, 0]
        for cell in range(len(self.label)):
            if self.label[cell] != -1:
                counts[self.label[cell]] += 1
        self.default = 0
        for move in range(1, 4):
            if counts[move] > counts[self.default]:
                self.default = move
        grid = self.world.grid
        for cell in range(len(self.label)):
            if grid.is_wall(grid.row(cell), grid.col(cell)) or cell == self.world.goal:
                continue
            if self.move(cell) != self.shown[cell]:
                self.shown[cell] = self.move(cell)
                self.view.set_text(grid.row(cell), grid.col(cell), ARROWS[self.shown[cell]])

    def demonstrate(self, max_steps: int) -> None:
        """Behaviour cloning's data: the expert walks from the start to the goal and every cell it
        passes through is labelled with the move it made there."""
        cell = self.world.start
        steps = 0
        while cell != self.world.goal and steps < max_steps:
            self.ask_expert(cell)
            cell = self.world.after(cell, self.world.expert_move(cell))
            steps += 1

    def walk(self, max_steps: int, shown: bool) -> tuple[list[int], bool]:
        """One episode of the learner acting on its own table, with slips. Returns the cells it stood
        in and whether it reached the goal."""
        world = self.world
        cell = world.start
        visited = []
        if shown:
            self.view.mark_cell(cell, "active")
        while cell != world.goal and len(visited) < max_steps:
            visited.append(cell)
            arrived = world.after(cell, world.slipped(self.move(cell)))
            if shown and arrived != cell:
                self.view.mark_cell(cell, "done" if self.label[cell] != -1 else "idle")
                self.view.mark_cell(arrived, "active")
            cell = arrived
        if shown:
            self.view.mark_cell(cell, "target" if cell == world.goal else "done" if self.label[cell] != -1 else "idle")
        return visited, cell == world.goal

    def success_rate(self, trials: int, max_steps: int, shown: bool) -> int:
        """The share of `trials` episodes that reach the goal, in percent. The first can be shown move by move."""
        reached = 0
        for trial in range(trials):
            _, success = self.walk(max_steps, shown and trial == 0)
            if trial == 0 and shown:
                where = "reaches the goal" if success else "never reaches the goal"
                self.t.note(f"The learner's first test walk {where}")
            reached += 1 if success else 0
        return (100 * reached) // trials


def train(world: World, learner: Learner, method: str, demos: int, rounds: int, rollouts: int, trials: int,
          max_steps: int, chart: TracedPlot, t: Tracer) -> list[int]:
    """Clone the expert, then improve the table for `rounds` rounds: by DAgger (the learner walks, the
    expert labels where it went) or by cloning alone (the expert simply demonstrates again).
    Returns the success rate after cloning and after every round."""
    for _ in range(demos):
        learner.demonstrate(max_steps)
    learner.fit()
    rates = []
    for round_number in range(rounds + 1):
        if round_number > 0:
            for _ in range(rollouts):
                if method == "dagger":
                    visited, _ = learner.walk(max_steps, False)
                    for cell in visited:
                        learner.ask_expert(cell)
                else:
                    learner.demonstrate(max_steps)
            learner.fit()
        t.set("round", round_number)
        t.set("expert queries", learner.queries)
        labelled = sum(1 for move in learner.label if move != -1)
        t.set("labelled cells", labelled)
        rate = learner.success_rate(trials, max_steps, round_number == 0 or round_number == rounds)
        rates.append(rate)
        chart.add("success", round_number, rate)
        t.set("success %", rate)
    return rates


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Labelled by the expert")
    t.legend("active", "Learner")
    t.legend("target", "Goal")
    grid = t.grid("expert", input["world"])
    view = t.grid("learner", input["world"])
    start, goal = grid.cell(*input["start"]), grid.cell(*input["goal"])
    world = World(grid, start, goal, input["slip"], Prng(input["seed"]))
    grid.mark_cell(goal, "target")
    view.mark_cell(goal, "target")
    for cell in range(grid.size()):
        if cell != goal and not grid.is_wall(grid.row(cell), grid.col(cell)):
            grid.set_text(grid.row(cell), grid.col(cell), ARROWS[world.expert_move(cell)])
    chart = t.plot("success rate", ["success"], "round", "walks that reach the goal, %")
    learner = Learner(world, view, t)
    method = input["method"]
    rates = train(world, learner, method, input["demos"], input["rounds"], input["rollouts"], input["trials"],
                  input["max_steps"], chart, t)
    if rates[-1] == 100:
        t.note(f"After {input['rounds']} rounds every test walk reaches the goal")
    elif method == "dagger":
        t.note(f"After {input['rounds']} rounds {rates[-1]}% of the test walks reach the goal")
    else:
        t.note(f"More demonstrations of the same path add nothing: still {rates[-1]}% after {input['rounds']} rounds")
