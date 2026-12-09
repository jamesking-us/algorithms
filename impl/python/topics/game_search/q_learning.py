"""Q-learning: learn how good every move is in every cell of a grid world, only by trying moves."""

from algoviz import Prng, TracedGrid, Tracer

ARROWS = ["↑", "→", "↓", "←"]  # the four moves, in the order of the table's columns
ROW_STEP = [-1, 0, 1, 0]
COL_STEP = [0, 1, 0, -1]


def hundredths(value: float) -> int:
    """A value as a whole number of hundredths, rounded to the nearest: the cells on screen hold integers."""
    if value < 0:
        return -int(-value * 100.0 + 0.5)
    return int(value * 100.0 + 0.5)


def best_of(estimates: list[float]) -> int:
    """The move with the highest estimate, the first of them if several are equal."""
    best = 0
    for move in range(1, 4):
        if estimates[move] > estimates[best]:
            best = move
    return best


class QLearning:
    """An agent in a grid world, and its estimate of every move in every cell.

    Reaching the goal is worth +1 and falling into the pit -1, and either ends an episode. Every
    move earns the step reward and always succeeds, except that a move into a wall or off the
    grid leaves the agent where it is.
    """

    def __init__(
        self,
        world: TracedGrid,
        start: int,
        goal: int,
        pit: int,
        step_reward: float,
        discount: float,
        learning_rate: float,
        epsilon: float,
        prng: Prng,
        t: Tracer,
    ) -> None:
        self.world = world
        self.start, self.goal, self.pit = start, goal, pit
        self.step_reward, self.discount = step_reward, discount
        self.learning_rate, self.epsilon = learning_rate, epsilon
        self.prng = prng
        self.t = t
        self.q = [[0.0] * 4 for _ in range(world.size())]
        self.tried = [[False] * 4 for _ in range(world.size())]
        # The table has a row for every cell in which the agent has a choice to make.
        self.row_of = [-1] * world.size()
        labels = []
        for cell in range(world.size()):
            if cell != goal and cell != pit and not world.is_wall(world.row(cell), world.col(cell)):
                self.row_of[cell] = len(labels)
                labels.append(f"{world.row(cell)},{world.col(cell)}")
        self.table = t.table("q", labels, ARROWS)
        world.set_cell(goal, 100)
        world.mark_cell(goal, "target")
        world.set_cell(pit, -100)
        world.mark_cell(pit, "rejected")

    def after(self, cell: int, move: int) -> int:
        """The cell a move leads to: the same cell when a wall or the edge is in the way."""
        r, c = self.world.row(cell) + ROW_STEP[move], self.world.col(cell) + COL_STEP[move]
        if r < 0 or r >= self.world.rows() or c < 0 or c >= self.world.cols() or self.world.is_wall(r, c):
            return cell
        return self.world.cell(r, c)

    def worth(self, cell: int) -> float:
        """What being in a cell is worth: the exits are given, elsewhere it is the estimate of the best move."""
        if cell == self.goal:
            return 1.0
        if cell == self.pit:
            return -1.0
        return self.q[cell][best_of(self.q[cell])]

    def choose(self, cell: int) -> int:
        """Mostly the best move known so far, but now and then a random one, so that every move gets tried."""
        if self.prng.next_double() < self.epsilon:
            self.t.note("A random move this time, to explore")
            return self.prng.next_int(4)
        return best_of(self.q[cell])

    def run_episode(self, max_steps: int) -> int:
        """Walk from the start until an exit or the step limit, learning from every move. Returns the steps taken."""
        cell = self.start
        self.world.mark_cell(cell, "active")
        steps = 0
        while cell != self.goal and cell != self.pit and steps < max_steps:
            move = self.choose(cell)
            self.table.mark(self.row_of[cell], move, "active")
            arrived = self.after(cell, move)
            if arrived != cell:
                self.world.mark_cell(cell, "idle")
                if arrived != self.goal and arrived != self.pit:
                    self.world.mark_cell(arrived, "active")
            steps += 1

            # What the move turned out to be worth: its reward, and the discounted worth of where it led.
            target = self.step_reward + self.discount * self.worth(arrived)
            self.t.set("target", hundredths(target))
            before = hundredths(self.worth(cell))
            # Move the estimate part of the way from what it was towards the target.
            self.q[cell][move] += self.learning_rate * (target - self.q[cell][move])
            self.tried[cell][move] = True
            self.table.set(self.row_of[cell], move, hundredths(self.q[cell][move]))
            if hundredths(self.worth(cell)) != before:
                self.world.set_cell(cell, hundredths(self.worth(cell)))
            self.table.mark(self.row_of[cell], move, "idle")
            cell = arrived
        if cell != self.goal and cell != self.pit:
            self.world.mark_cell(cell, "idle")
        self.t.set("target", None)
        return steps

    def show_changes(self, shown: list[list[float]], shown_tried: list[list[bool]]) -> None:
        """Bring both tables up to date, given the estimates they showed last."""
        for cell in range(self.world.size()):
            if self.row_of[cell] == -1:
                continue
            for move in range(4):
                changed = hundredths(self.q[cell][move]) != hundredths(shown[cell][move])
                if self.tried[cell][move] and (changed or not shown_tried[cell][move]):
                    self.table.set(self.row_of[cell], move, hundredths(self.q[cell][move]))
            if hundredths(self.worth(cell)) != hundredths(shown[cell][best_of(shown[cell])]):
                self.world.set_cell(cell, hundredths(self.worth(cell)))

    def learn(self, episodes: int, max_steps: int) -> None:
        """Run the episodes. The first is shown move by move, the rest only by what they changed.

        The tables are brought up to date after episodes 2, 4, 8 and so on, and after the last one.
        The chart shows the average length of the episodes since the previous point.
        """
        t = self.t
        chart = t.plot("length", ["steps"], "episode", "steps per episode")
        shown = [list(row) for row in self.q]
        shown_tried = [list(row) for row in self.tried]
        next_report = 1
        steps = 0
        since = 0
        t.set("episode", 1)
        for episode in range(1, episodes + 1):
            steps += self.run_episode(max_steps)
            since += 1
            if episode != next_report and episode != episodes:
                continue
            if episode > 1:
                t.resume()
                t.set("episode", episode)
                self.show_changes(shown, shown_tried)
            chart.add("steps", episode, steps / since)
            if episode == episodes:
                break
            if episode == 1:
                t.note(
                    "Later episodes repeat exactly these steps. From here on the tables are "
                    "brought up to date after episodes 2, 4, 8 and so on"
                )
            shown = [list(row) for row in self.q]
            shown_tried = [list(row) for row in self.tried]
            next_report = 2 * next_report
            steps = 0
            since = 0
            t.pause()  # the episodes up to the next report run, but their steps are not recorded

    def greedy_path(self) -> list[int]:
        """Follow the best known move from the start until an exit. Returns the cells passed through."""
        path = [self.start]
        on_path = [False] * self.world.size()
        cell = self.start
        while cell != self.goal and cell != self.pit:
            on_path[cell] = True
            self.world.mark_cell(cell, "path")
            move = best_of(self.q[cell])
            self.table.mark(self.row_of[cell], move, "path")
            cell = self.after(cell, move)
            if on_path[cell]:
                self.t.note(
                    "The best known moves from the start never reach an exit: not enough has been learned yet"
                )
                return path
            path.append(cell)
        if cell == self.goal:
            self.t.note(f"The best known moves from the start reach the goal in {len(path) - 1} steps")
        else:
            self.t.note(f"The best known moves from the start end in the pit after {len(path) - 1} steps")
        return path


def run(input: dict, t: Tracer) -> None:
    world = t.grid("world", input["world"])
    agent = QLearning(
        world,
        world.cell(*input["start"]),
        world.cell(*input["goal"]),
        world.cell(*input["pit"]),
        input["step_reward"],
        input["discount"],
        input["learning_rate"],
        input["epsilon"],
        Prng(input["seed"]),
        t,
    )
    agent.learn(input["episodes"], input["max_steps"])
    agent.greedy_path()
