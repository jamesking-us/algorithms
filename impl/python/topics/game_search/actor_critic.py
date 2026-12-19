"""One-step actor-critic: learn a policy (the actor) and an estimate of how good each state is (the critic)
together. After every single move the critic compares what it expected with the reward received plus what
it expects from the next state; that difference, the temporal-difference error, corrects the critic and
tells the actor whether the move was better or worse than usual. REINFORCE, which waits for the end of the
episode and uses the whole return, is included for comparison."""

from algoviz import Prng, TracedGrid, TracedPlot, Tracer, fmath

ARROWS = ["↑", "→", "↓", "←"]  # the four moves, in the order of the preferences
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


def best_of(values: list[float]) -> int:
    """The position of the largest value, the first of them if several are equal."""
    best = 0
    for move in range(1, len(values)):
        if values[move] > values[best]:
            best = move
    return best


def two_places(value: float) -> float:
    """A value rounded to two decimal places, for showing."""
    if value < 0:
        return -int(-value * 100.0 + 0.5) / 100.0
    return int(value * 100.0 + 0.5) / 100.0


class Agent:
    """An agent in a grid world. Every move earns the step reward (a cost, when it is negative) and
    reaching the goal ends the episode. A move into a wall or off the grid leaves the agent where it is.

    The actor is a table of preferences, one per move per cell, turned into probabilities by a softmax.
    The critic is a table with one number per cell: the return it expects from there on.
    """

    def __init__(self, world: TracedGrid, start: int, goal: int, step_reward: float, discount: float,
                 actor_rate: float, critic_rate: float, prng: Prng) -> None:
        self.world = world
        self.start, self.goal = start, goal
        self.step_reward, self.discount = step_reward, discount
        self.actor_rate, self.critic_rate = actor_rate, critic_rate
        self.prng = prng
        self.preference = [[0.0] * 4 for _ in range(world.size())]
        self.value = [0.0] * world.size()  # the critic; the goal's entry stays 0

    def after(self, cell: int, move: int) -> int:
        """The cell a move leads to: the same cell when a wall or the edge is in the way."""
        r, c = self.world.row(cell) + ROW_STEP[move], self.world.col(cell) + COL_STEP[move]
        if r < 0 or r >= self.world.rows() or c < 0 or c >= self.world.cols() or self.world.is_wall(r, c):
            return cell
        return self.world.cell(r, c)

    def reinforce(self, cell: int, move: int, signal: float) -> None:
        """Move the preferences of a cell along the gradient of log(probability of the move made),
        scaled by a signal that says how good the move turned out to be."""
        probabilities = softmax(self.preference[cell])
        for other in range(4):
            # d log p(made) / d preference(other) is 1 - p for the move made and -p for the others.
            gradient = (1.0 if other == move else 0.0) - probabilities[other]
            self.preference[cell][other] += self.actor_rate * signal * gradient

    def actor_critic_episode(self, max_steps: int, watcher: "Display | None") -> float:
        """One episode in which both tables are updated after every move. Returns the episode's return."""
        cell = self.start
        total = 0.0
        steps = 0
        while cell != self.goal and steps < max_steps:
            move = sample(softmax(self.preference[cell]), self.prng.next_double())
            arrived = self.after(cell, move)
            # The temporal-difference error: the reward plus what the critic expects next, less what it expected.
            error = self.step_reward + self.discount * self.value[arrived] - self.value[cell]
            self.value[cell] += self.critic_rate * error
            self.reinforce(cell, move, error)
            total += self.step_reward
            steps += 1
            if watcher is not None:
                watcher.moved(cell, arrived, error)
            cell = arrived
        return total

    def reinforce_episode(self, max_steps: int, watcher: "Display | None") -> float:
        """One episode of REINFORCE: walk to the end first, then update every move made by the return
        that followed it. Returns the episode's return."""
        cells: list[int] = []
        moves: list[int] = []
        cell = self.start
        while cell != self.goal and len(moves) < max_steps:
            move = sample(softmax(self.preference[cell]), self.prng.next_double())
            arrived = self.after(cell, move)
            cells.append(cell)
            moves.append(move)
            if watcher is not None:
                watcher.moved(cell, arrived, 0.0)
            cell = arrived
        after = 0.0
        returns = [0.0] * len(moves)
        for step in range(len(moves) - 1, -1, -1):
            after = self.step_reward + self.discount * after
            returns[step] = after
        for step in range(len(moves)):
            self.reinforce(cells[step], moves[step], returns[step])
        return self.step_reward * len(moves)


class Display:
    """The pictures of one agent: its likeliest move in every cell and, for actor-critic, the critic's values."""

    def __init__(self, agent: Agent, world: TracedGrid, critic: TracedGrid | None, t: Tracer) -> None:
        self.agent = agent
        self.world = world
        self.critic = critic
        self.t = t
        self.arrow = [-1] * world.size()
        self.at = agent.start  # where the agent is in the episode that is shown in full

    def moved(self, cell: int, arrived: int, error: float) -> None:
        """One move of the episode that is shown in full: where the agent went and, for actor-critic,
        the error the critic found and the value it corrected."""
        world = self.world
        if self.critic is not None:
            self.t.set("TD error", two_places(error))
            self.critic.set_real(world.row(cell), world.col(cell), two_places(self.agent.value[cell]))
        if arrived != cell:
            world.mark_cell(cell, "idle")
            world.mark_cell(arrived, "target" if arrived == self.agent.goal else "active")
            self.at = arrived

    def clear_walk(self) -> None:
        """Take the agent off the grid when the episode shown in full is over."""
        if self.at != self.agent.goal:
            self.world.mark_cell(self.at, "idle")
        if self.critic is not None:
            self.t.set("TD error", None)

    def show(self) -> None:
        agent, world = self.agent, self.world
        for cell in range(world.size()):
            r, c = world.row(cell), world.col(cell)
            if world.is_wall(r, c) or cell == agent.goal:
                continue
            likeliest = best_of(softmax(agent.preference[cell]))
            if likeliest != self.arrow[cell]:
                self.arrow[cell] = likeliest
                world.set_text(r, c, ARROWS[likeliest])
            if self.critic is not None:
                self.critic.set_real(r, c, two_places(agent.value[cell]))


def train(agent: Agent, method: str, episodes: int, max_steps: int, chart_every: int, chart: TracedPlot,
          display: Display | None, t: Tracer) -> list[float]:
    """Run the episodes and chart the average return of every `chart_every` of them. With a display, the
    first episode is shown move by move and the tables after episodes 4, 16, 64 and so on.
    Returns the charted averages."""
    averages = []
    total = 0.0
    next_report = 1
    if display is not None:
        display.show()
        t.set("episode", 1)
    for episode in range(1, episodes + 1):
        watcher = display if episode == 1 else None
        if watcher is not None:
            display.world.mark_cell(agent.start, "active")
        if method == "actor-critic":
            total += agent.actor_critic_episode(max_steps, watcher)
        else:
            total += agent.reinforce_episode(max_steps, watcher)
        if episode % chart_every == 0:
            averages.append(total / chart_every)
            chart.add(method, episode, averages[-1])
            total = 0.0
        if display is not None and (episode == next_report or episode == episodes):
            t.set("episode", episode)
            display.show()
            if episode == 1:
                display.clear_walk()
            if episode == 1 and episodes > 1:
                t.note("Later episodes repeat exactly this. From here on the tables are brought up to date "
                       "after episodes 4, 16, 64 and so on")
            next_report = 4 * next_report
    return averages


def likeliest_path(agent: Agent, world: TracedGrid, t: Tracer) -> int:
    """Follow the likeliest move from the start. Returns the number of steps to the goal, or -1 if
    the moves go round in a circle."""
    on_path = [False] * world.size()
    cell = agent.start
    steps = 0
    while cell != agent.goal:
        on_path[cell] = True
        world.mark_cell(cell, "path")
        cell = agent.after(cell, best_of(softmax(agent.preference[cell])))
        if on_path[cell]:
            t.note("The likeliest moves from the start never reach the goal")
            return -1
        steps += 1
    t.note(f"The likeliest moves from the start reach the goal in {steps} steps")
    return steps


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Agent")
    t.legend("target", "Goal")
    t.legend("path", "Likeliest moves")
    methods = input["methods"]
    world = t.grid("policy", input["world"])
    start, goal = world.cell(*input["start"]), world.cell(*input["goal"])
    world.mark_cell(goal, "target")
    critic = None
    if methods[-1] == "actor-critic":
        critic = t.grid("critic", input["world"])
        critic.mark_cell(goal, "target")
    chart = t.plot("return", methods, "episode", "return per episode")
    for k, method in enumerate(methods):
        # Every method starts from the same seed. Only the last one listed is shown in the grids.
        agent = Agent(world, start, goal, input["step_reward"], input["discount"], input["actor_rate"],
                      input["critic_rate"], Prng(input["seed"]))
        last = k == len(methods) - 1
        train(agent, method, input["episodes"], input["max_steps"], input["chart_every"], chart,
              Display(agent, world, critic, t) if last else None, t)
        if last:
            likeliest_path(agent, world, t)
