"""Policy gradient (REINFORCE): keep a preference for every move in every cell, turn the preferences into
probabilities with a softmax, walk whole episodes by sampling from them, and after each episode push the
preference of every move made up or down in proportion to the return that followed it."""

from algoviz import Prng, TracedGrid, Tracer, fmath

ARROWS = ["↑", "→", "↓", "←"]  # the four moves, in the order of the table's columns
ROW_STEP = [-1, 0, 1, 0]
COL_STEP = [0, 1, 0, -1]


def softmax(preferences: list[float]) -> list[float]:
    """Probabilities proportional to exp(preference). The largest is subtracted first so exp cannot overflow."""
    top = preferences[0]
    for value in preferences:
        if value > top:
            top = value
    weights = [fmath.exp(value - top) for value in preferences]
    total = 0.0
    for weight in weights:
        total += weight
    return [weight / total for weight in weights]


def sample(probabilities: list[float], u: float) -> int:
    """The move whose slice of [0, 1) contains u, the slices being as wide as the probabilities."""
    edge = 0.0
    for move in range(len(probabilities) - 1):
        edge += probabilities[move]
        if u < edge:
            return move
    return len(probabilities) - 1


def returns_of(rewards: list[float], discount: float) -> list[float]:
    """The return after each step: its reward plus the discounted return of the rest of the episode."""
    result = [0.0] * len(rewards)
    after = 0.0
    for step in range(len(rewards) - 1, -1, -1):
        after = rewards[step] + discount * after
        result[step] = after
    return result


def percent(probability: float) -> int:
    """A probability as a whole number of percent, rounded to the nearest."""
    return int(probability * 100.0 + 0.5)


def two_places(value: float) -> float:
    """A value rounded to two decimal places, for showing."""
    if value < 0:
        return -int(-value * 100.0 + 0.5) / 100.0
    return int(value * 100.0 + 0.5) / 100.0


def best_of(values: list[float]) -> int:
    """The position of the largest value, the first of them if several are equal."""
    best = 0
    for move in range(1, len(values)):
        if values[move] > values[best]:
            best = move
    return best


class Reinforce:
    """An agent in a grid world whose only knowledge is a table of preferences, one per move per cell.

    Every move earns the step reward (a cost, when it is negative), reaching the goal earns the goal
    reward as well and ends the episode. A move into a wall or off the grid leaves the agent where it is.
    """

    def __init__(self, world: TracedGrid, start: int, goal: int, step_reward: float, goal_reward: float,
                 discount: float, learning_rate: float, use_baseline: bool, prng: Prng, t: Tracer) -> None:
        self.world = world
        self.start, self.goal = start, goal
        self.step_reward, self.goal_reward, self.discount = step_reward, goal_reward, discount
        self.learning_rate = learning_rate
        self.use_baseline = use_baseline
        self.prng = prng
        self.t = t
        self.preference = [[0.0] * 4 for _ in range(world.size())]
        self.baseline = 0.0  # the average of the returns seen in earlier episodes
        self.seen = 0  # how many returns that average is over
        # The table has a row for every cell in which the agent has a choice to make.
        self.row_of = [-1] * world.size()
        labels = []
        for cell in range(world.size()):
            if cell != goal and not world.is_wall(world.row(cell), world.col(cell)):
                self.row_of[cell] = len(labels)
                labels.append(f"{world.row(cell)},{world.col(cell)}")
        self.table = t.table("policy", labels, ARROWS)
        self.shown = [[-1] * 4 for _ in range(world.size())]  # the percentages the table shows
        self.shown_arrow = [-1] * world.size()
        world.mark_cell(goal, "target")

    def after(self, cell: int, move: int) -> int:
        """The cell a move leads to: the same cell when a wall or the edge is in the way."""
        r, c = self.world.row(cell) + ROW_STEP[move], self.world.col(cell) + COL_STEP[move]
        if r < 0 or r >= self.world.rows() or c < 0 or c >= self.world.cols() or self.world.is_wall(r, c):
            return cell
        return self.world.cell(r, c)

    def run_episode(self, max_steps: int) -> tuple[list[int], list[int], list[float]]:
        """Walk from the start, sampling every move from the policy, until the goal or the step limit.
        Returns the cells stood in, the moves made there and the rewards they earned."""
        cells: list[int] = []
        moves: list[int] = []
        rewards: list[float] = []
        cell = self.start
        self.world.mark_cell(cell, "active")
        while cell != self.goal and len(moves) < max_steps:
            move = sample(softmax(self.preference[cell]), self.prng.next_double())
            arrived = self.after(cell, move)
            cells.append(cell)
            moves.append(move)
            rewards.append(self.step_reward + (self.goal_reward if arrived == self.goal else 0.0))
            if arrived != cell:
                self.world.mark_cell(cell, "idle")
                self.world.mark_cell(arrived, "active")
            cell = arrived
        self.world.mark_cell(cell, "target" if cell == self.goal else "idle")
        return cells, moves, rewards

    def learn_from(self, cells: list[int], moves: list[int], rewards: list[float]) -> None:
        """The REINFORCE update. For every step of the episode, move the preferences of its cell along the
        gradient of log(probability of the move made), scaled by the return that followed, less the baseline."""
        returns = returns_of(rewards, self.discount)
        baseline = self.baseline if self.use_baseline else 0.0
        for step in range(len(moves)):
            cell = cells[step]
            probabilities = softmax(self.preference[cell])
            signal = returns[step] - baseline
            for move in range(4):
                # d log p(made) / d preference(move) is 1 - p for the move made and -p for the others.
                gradient = (1.0 if move == moves[step] else 0.0) - probabilities[move]
                self.preference[cell][move] += self.learning_rate * signal * gradient
        for value in returns:
            self.seen += 1
            self.baseline += (value - self.baseline) / self.seen

    def show(self) -> None:
        """Bring the table of probabilities and the arrows on the grid up to date."""
        for cell in range(self.world.size()):
            if self.row_of[cell] == -1:
                continue
            probabilities = softmax(self.preference[cell])
            for move in range(4):
                if percent(probabilities[move]) != self.shown[cell][move]:
                    self.shown[cell][move] = percent(probabilities[move])
                    self.table.set(self.row_of[cell], move, self.shown[cell][move])
            likeliest = best_of(probabilities)
            if likeliest != self.shown_arrow[cell]:
                self.shown_arrow[cell] = likeliest
                self.world.set_text(self.world.row(cell), self.world.col(cell), ARROWS[likeliest])

    def train(self, episodes: int, max_steps: int, chart_every: int) -> None:
        """Run the episodes. The first is shown move by move; after that the table is brought up to date after
        episodes 4, 16, 64 and so on, and the chart gets the average return of every `chart_every` episodes."""
        t = self.t
        chart = t.plot("return", ["average return"], "episode", "return per episode")
        self.show()
        next_report = 1
        total = 0.0
        t.set("episode", 1)
        for episode in range(1, episodes + 1):
            cells, moves, rewards = self.run_episode(max_steps)
            for reward in rewards:
                total += reward
            if episode == 1:
                t.note(f"The episode ended after {len(moves)} moves. Now every move made is pushed up or down "
                       "by the return that followed it")
            self.learn_from(cells, moves, rewards)
            t.resume()  # if it was paused: what follows is recorded
            if episode % chart_every == 0:
                chart.add("average return", episode, total / chart_every)
                total = 0.0
            if episode == next_report or episode == episodes:
                t.set("episode", episode)
                if self.use_baseline:
                    t.set("baseline", two_places(self.baseline))
                self.show()
                if episode == 1 and episodes > 1:
                    t.note("Later episodes repeat exactly this. From here on the table is brought up to date "
                           "after episodes 4, 16, 64 and so on")
                next_report = 4 * next_report
            if episode < episodes:
                t.pause()  # the next episode runs, but its moves are not recorded

    def likeliest_path(self) -> list[int]:
        """Follow the likeliest move from the start until the goal. Returns the cells passed through."""
        path = [self.start]
        on_path = [False] * self.world.size()
        cell = self.start
        while cell != self.goal:
            on_path[cell] = True
            self.world.mark_cell(cell, "path")
            move = best_of(softmax(self.preference[cell]))
            self.table.mark(self.row_of[cell], move, "path")
            cell = self.after(cell, move)
            if on_path[cell]:
                self.t.note("The likeliest moves from the start never reach the goal")
                return path
            path.append(cell)
        self.t.note(f"The likeliest moves from the start reach the goal in {len(path) - 1} steps")
        return path


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Agent")
    t.legend("target", "Goal")
    t.legend("path", "Likeliest moves")
    world = t.grid("world", input["world"])
    agent = Reinforce(world, world.cell(*input["start"]), world.cell(*input["goal"]), input["step_reward"],
                      input["goal_reward"], input["discount"], input["learning_rate"], input["baseline"],
                      Prng(input["seed"]), t)
    agent.train(input["episodes"], input["max_steps"], input["chart_every"])
    agent.likeliest_path()
