"""SARSA: learn how good every move is by following your own exploring policy, on a grid with a cliff."""

from algoviz import Prng, TracedGrid, Tracer

ARROWS = ["↑", "→", "↓", "←"]  # the four moves, in the order of the table's columns
ROW_STEP = [-1, 0, 1, 0]
COL_STEP = [0, 1, 0, -1]
STEP_REWARD = -1.0  # every move costs one
CLIFF_REWARD = -100.0  # and stepping off the cliff a hundred, and back to the start


def best_of(estimates: list[float]) -> int:
    """The move with the highest estimate, the first of them if several are equal."""
    best = 0
    for move in range(1, 4):
        if estimates[move] > estimates[best]:
            best = move
    return best


class Sarsa:
    """An agent on a grid world with a cliff, and its estimate of every move in every cell.

    Every move costs 1. A move off the grid leaves the agent where it is; a move onto the cliff
    costs 100 and puts it back at the start. An episode ends at the goal.
    """

    def __init__(
        self,
        world: TracedGrid,
        start: int,
        goal: int,
        cliff: list[bool],
        discount: float,
        learning_rate: float,
        epsilon: float,
        prng: Prng,
        t: Tracer,
    ) -> None:
        self.world = world
        self.start, self.goal, self.cliff = start, goal, cliff
        self.discount, self.learning_rate, self.epsilon = discount, learning_rate, epsilon
        self.prng = prng
        self.t = t
        self.q = [[0.0] * 4 for _ in range(world.size())]
        # The table has a row for every cell in which the agent has a choice to make.
        self.row_of = [-1] * world.size()
        labels = []
        for cell in range(world.size()):
            if cell != goal and not cliff[cell]:
                self.row_of[cell] = len(labels)
                labels.append(f"{world.row(cell)},{world.col(cell)}")
        self.table = t.table("q", labels, ARROWS)
        for cell in range(world.size()):
            if cliff[cell]:
                world.set_cell(cell, -100)
                world.mark_cell(cell, "rejected")
        world.mark_cell(goal, "target")

    def after(self, cell: int, move: int) -> int:
        """The cell a move leads to: the same cell when the edge is in the way."""
        r, c = self.world.row(cell) + ROW_STEP[move], self.world.col(cell) + COL_STEP[move]
        if r < 0 or r >= self.world.rows() or c < 0 or c >= self.world.cols():
            return cell
        return self.world.cell(r, c)

    def choose(self, cell: int) -> int:
        """Epsilon-greedy: mostly the best move known so far, but now and then a random one."""
        if self.prng.next_double() < self.epsilon:
            self.t.note("A random move this time, to explore")
            return self.prng.next_int(4)
        return best_of(self.q[cell])

    def run_episode(self, max_steps: int, shown_steps: int) -> float:
        """Walk from the start to the goal or the step limit, learning from every move. Returns the rewards collected.

        Only the first `shown_steps` moves are recorded.
        """
        cell = self.start
        self.world.mark_cell(cell, "active")
        move = self.choose(cell)
        total = 0.0
        steps = 0
        while cell != self.goal and steps < max_steps:
            if steps == shown_steps:
                self.world.mark_cell(cell, "idle")
                self.t.note("The rest of this episode runs without being shown")
                self.t.pause()
            self.table.mark(self.row_of[cell], move, "active")
            arrived = self.after(cell, move)
            reward = STEP_REWARD
            if self.cliff[arrived]:
                reward = CLIFF_REWARD
                self.t.note("Over the edge of the cliff: -100, and back to the start")
                arrived = self.start
            total += reward
            steps += 1
            if arrived != cell:
                self.world.mark_cell(cell, "idle")
                if arrived != self.goal:
                    self.world.mark_cell(arrived, "active")

            # The next move is chosen now, by the same exploring rule, and the update looks at it:
            # state, action, reward, state, action.
            following = 0
            ahead = 0.0
            if arrived != self.goal:
                following = self.choose(arrived)
                ahead = self.q[arrived][following]
            target = reward + self.discount * ahead
            before = self.q[cell][best_of(self.q[cell])]
            self.q[cell][move] += self.learning_rate * (target - self.q[cell][move])
            self.table.set_real(self.row_of[cell], move, self.q[cell][move])
            if self.q[cell][best_of(self.q[cell])] != before:
                self.world.set_real(self.world.row(cell), self.world.col(cell), self.q[cell][best_of(self.q[cell])])
            self.table.mark(self.row_of[cell], move, "idle")
            cell, move = arrived, following
        if cell != self.goal:
            self.world.mark_cell(cell, "idle")
        return total

    def show_changes(self, shown: list[list[float]]) -> None:
        """Bring both tables up to date, given the estimates they showed last."""
        for cell in range(self.world.size()):
            if self.row_of[cell] == -1:
                continue
            for move in range(4):
                if self.q[cell][move] != shown[cell][move]:
                    self.table.set_real(self.row_of[cell], move, self.q[cell][move])
            worth = self.q[cell][best_of(self.q[cell])]
            if worth != shown[cell][best_of(shown[cell])]:
                self.world.set_real(self.world.row(cell), self.world.col(cell), worth)

    def learn(self, episodes: int, max_steps: int, shown_steps: int) -> None:
        """Run the episodes. The first `shown_steps` moves are shown one by one, the rest only by what they changed.

        The tables are brought up to date after episodes 1, 8 and 64, and after the last one. The
        chart shows the average reward of every ten episodes.
        """
        t = self.t
        chart = t.plot("reward", ["reward"], "episode", "reward per episode")
        shown = [list(row) for row in self.q]
        next_report = 1
        total = 0.0
        t.set("episode", 1)
        for episode in range(1, episodes + 1):
            total += self.run_episode(max_steps, shown_steps)
            t.resume()
            if episode % 10 == 0:
                chart.add("reward", episode, total / 10)
                total = 0.0
            if episode == next_report or episode == episodes:
                t.set("episode", episode)
                self.show_changes(shown)
                shown = [list(row) for row in self.q]
                if episode == 1:
                    t.note("From here on the tables are brought up to date after episodes 8 and 64 and at the end")
                next_report = 8 * next_report
            t.pause()  # the next episode runs, but its steps are not recorded
        t.resume()

    def greedy_path(self) -> list[int]:
        """Follow the best known move from the start until the goal. Returns the cells passed through."""
        path = [self.start]
        on_path = [False] * self.world.size()
        cell = self.start
        while cell != self.goal:
            on_path[cell] = True
            self.world.mark_cell(cell, "path")
            move = best_of(self.q[cell])
            self.table.mark(self.row_of[cell], move, "path")
            cell = self.after(cell, move)
            if self.cliff[cell]:
                self.t.note("The best known moves from the start lead over the cliff: not enough has been learned yet")
                return path
            if on_path[cell]:
                self.t.note("The best known moves from the start go round in a circle: not enough has been learned yet")
                return path
            path.append(cell)
        self.t.note(f"The best known moves from the start reach the goal in {len(path) - 1} steps")
        return path


def run(input: dict, t: Tracer) -> None:
    world = t.grid("world", input["world"])
    cliff = [False] * world.size()
    for r, c in input["cliff"]:
        cliff[world.cell(r, c)] = True
    agent = Sarsa(
        world,
        world.cell(*input["start"]),
        world.cell(*input["goal"]),
        cliff,
        input["discount"],
        input["learning_rate"],
        input["epsilon"],
        Prng(input["seed"]),
        t,
    )
    agent.learn(input["episodes"], input["max_steps"], input["shown_steps"])
    agent.greedy_path()
