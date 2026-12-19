"""Dyna-Q: Q-learning that also learns a model of the world and practises on it. After every real move the agent
updates its value of that move (as Q-learning does) and records in its model where the move led and what it
earned. Then it makes n planning updates: each picks a move it has made before, at random, asks the model what
happens, and applies the same Q-learning update as if the move had been made again. With n = 0 this is plain
Q-learning; with more planning, news of the goal spreads back through the maze in fewer real episodes.

The model is only as good as its experience: when the maze changes, the model keeps describing the old maze
until a real move into the new wall corrects it. Several agents with different n run side by side on the same
maze; one of them is drawn."""

from algoviz import Prng, TracedGrid, Tracer

ARROWS = ["↑", "→", "↓", "←"]  # the four moves, in the order of the model table's columns
ROW_STEP = [-1, 0, 1, 0]
COL_STEP = [0, 1, 0, -1]


class Maze:
    """The true world: open cells and walls, some of which can change. A move into a wall or off the grid
    leaves the agent where it is. Reaching the goal earns 1 and ends the episode; every other move earns 0."""

    def __init__(self, grid: TracedGrid, start: int, goal: int, closed: list[int]) -> None:
        self.grid = grid
        self.start, self.goal = start, goal
        self.closed = [False] * grid.size()  # walls that are not walls of the grid itself and may open
        for cell in closed:
            self.closed[cell] = True

    def blocked(self, r: int, c: int) -> bool:
        if r < 0 or r >= self.grid.rows() or c < 0 or c >= self.grid.cols():
            return True
        return self.grid.is_wall(r, c) or self.closed[self.grid.cell(r, c)]

    def step(self, cell: int, move: int) -> tuple[float, int]:
        r, c = self.grid.row(cell) + ROW_STEP[move], self.grid.col(cell) + COL_STEP[move]
        after = cell if self.blocked(r, c) else self.grid.cell(r, c)
        return (1.0 if after == self.goal else 0.0), after

    def shortest(self) -> int:
        """The fewest moves from the start to the goal, by breadth-first search."""
        distance = [-1] * self.grid.size()
        distance[self.start] = 0
        frontier = [self.start]
        head = 0
        while head < len(frontier):
            cell = frontier[head]
            head += 1
            for move in range(4):
                _, after = self.step(cell, move)
                if distance[after] == -1:
                    distance[after] = distance[cell] + 1
                    frontier.append(after)
        return distance[self.goal]


class Agent:
    """Q values for every move in every cell, a model of the moves made so far, and its own random numbers."""

    def __init__(self, maze: Maze, planning: int, alpha: float, gamma: float, epsilon: float, prng: Prng) -> None:
        self.maze = maze
        self.planning = planning
        self.alpha, self.gamma, self.epsilon = alpha, gamma, epsilon
        self.prng = prng
        size = maze.grid.size()
        self.q = [[0.0] * 4 for _ in range(size)]
        self.model: list[list[tuple[float, int] | None]] = [[None] * 4 for _ in range(size)]
        self.seen: list[tuple[int, int]] = []  # the moves in the model, in the order they were first made

    def greedy(self, cell: int) -> list[int]:
        """The moves with the highest Q value in a cell."""
        best = self.q[cell][0]
        for move in range(1, 4):
            best = max(best, self.q[cell][move])
        return [move for move in range(4) if self.q[cell][move] == best]

    def choose(self, cell: int) -> int:
        """Epsilon-greedy: usually a best move (ties broken at random), sometimes any move."""
        if self.prng.next_double() < self.epsilon:
            return self.prng.next_int(4)
        best = self.greedy(cell)
        return best[0] if len(best) == 1 else best[self.prng.next_int(len(best))]

    def update(self, cell: int, move: int, reward: float, after: int) -> None:
        """The Q-learning update towards the reward plus the discounted value of the best next move."""
        future = 0.0
        if after != self.maze.goal:
            future = self.q[after][0]
            for m in range(1, 4):
                future = max(future, self.q[after][m])
        self.q[cell][move] += self.alpha * (reward + self.gamma * future - self.q[cell][move])

    def episode(self, max_steps: int) -> int:
        """One real episode from the start, with planning after every move. Returns the number of moves."""
        cell = self.maze.start
        steps = 0
        while cell != self.maze.goal and steps < max_steps:
            move = self.choose(cell)
            reward, after = self.maze.step(cell, move)
            self.update(cell, move, reward, after)
            if self.model[cell][move] is None:
                self.seen.append((cell, move))
            self.model[cell][move] = (reward, after)
            for _ in range(self.planning):
                was, made = self.seen[self.prng.next_int(len(self.seen))]
                imagined_reward, imagined_after = self.model[was][made]
                self.update(was, made, imagined_reward, imagined_after)
            cell = after
            steps += 1
        return steps


class View:
    """Draws one agent: its greedy move as an arrow in every cell it values, and its model as a table that
    gains a row for each cell the agent has moved from."""

    def __init__(self, t: Tracer, agent: Agent, show_model: bool) -> None:
        self.agent = agent
        self.grid = agent.maze.grid
        self.arrows = [""] * self.grid.size()
        self.rows = [-1] * self.grid.size()
        self.known: list[list[int]] = [[-2] * 4 for _ in range(self.grid.size())]  # the destination each model cell shows
        self.table = t.table("model", [], ARROWS) if show_model else None

    def name(self, cell: int) -> str:
        return f"{self.grid.row(cell)},{self.grid.col(cell)}"

    def show(self) -> None:
        agent = self.agent
        for cell in range(self.grid.size()):
            if cell == agent.maze.goal or self.grid.is_wall(self.grid.row(cell), self.grid.col(cell)):
                continue
            best = agent.greedy(cell)
            arrow = ARROWS[best[0]] if agent.q[cell][best[0]] > 0.0 else ""
            if arrow != self.arrows[cell]:
                self.arrows[cell] = arrow
                if arrow == "":
                    self.grid.clear(self.grid.row(cell), self.grid.col(cell))
                else:
                    self.grid.set_text(self.grid.row(cell), self.grid.col(cell), arrow)
        if self.table is None:
            return
        for cell, move in agent.seen:
            _, after = agent.model[cell][move]
            if self.rows[cell] == -1:
                self.rows[cell] = self.table.add_row(self.name(cell))
            if self.known[cell][move] != after:
                if self.known[cell][move] != -2:
                    self.table.mark(self.rows[cell], move, "rejected")
                self.known[cell][move] = after
                self.table.set_text(self.rows[cell], move, "stays" if after == cell else self.name(after))


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Goal")
    t.legend("active", "Start")
    t.legend("rejected", "Wall that moves / corrected by experience")
    grid = t.grid("maze", input["maze"])
    start = grid.cell(*input["start"])
    goal = grid.cell(*input["goal"])
    closed = [grid.cell(r, c) for r, c in input["closed"]]
    maze = Maze(grid, start, goal, closed)
    grid.mark_cell(start, "active")
    grid.mark_cell(goal, "target")
    for cell in closed:
        grid.mark_cell(cell, "rejected")
    plans: list[int] = input["planning"]
    agents = [Agent(maze, n, input["alpha"], input["gamma"], input["epsilon"], Prng(input["seed"])) for n in plans]
    shown = input["shown"]
    view = View(t, agents[shown], plans[shown] > 0)
    names = [f"n = {n}" for n in plans]
    chart = t.plot("steps per episode", names, "episode", "moves", log_y=True)
    chart.reference("shortest", maze.shortest())
    t.set("planning n", plans[shown])
    change = input["change"]
    for episode in range(1, input["episodes"] + 1):
        if change is not None and episode == change["episode"]:
            for r, c in change["close"]:
                maze.closed[grid.cell(r, c)] = True
                grid.mark(r, c, "rejected")
            for r, c in change["open"]:
                maze.closed[grid.cell(r, c)] = False
                grid.mark(r, c, "idle")
            chart.reference("shortest", maze.shortest())
            t.note("The maze changes. The agents' models still describe the old maze until real moves correct them")
        t.set("episode", episode)
        for a in range(len(agents)):
            steps = agents[a].episode(input["max_steps"])
            chart.add(names[a], episode, steps)
        view.show()
    for a in range(len(agents)):
        cell = start
        visited = [False] * grid.size()
        moves = 0
        while cell != goal and not visited[cell]:
            visited[cell] = True
            _, cell = maze.step(cell, agents[a].greedy(cell)[0])
            moves += 1
        result = f"reach the goal in {moves} moves" if cell == goal else "never reach the goal"
        t.note(f"{names[a]}: following its best moves from the start, it would {result}")
