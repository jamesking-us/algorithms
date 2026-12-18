"""Reward hacking: train an agent with tabular Q-learning on a reward that was written to encourage reaching
a goal but pays a bonus on every arrival at a checkpoint, and watch it learn to circle the checkpoint. Two
tallies are kept apart: the reward as it was specified, and the part of it the designer cared about."""

from algoviz import Prng, TracedGrid, Tracer

ARROWS = ["↑", "→", "↓", "←"]
ROW_STEP = [-1, 0, 1, 0]
COL_STEP = [0, 1, 0, -1]


def best_of(estimates: list[float]) -> int:
    """The move with the highest estimate, the first of them if several are equal."""
    best = 0
    for move in range(1, 4):
        if estimates[move] > estimates[best]:
            best = move
    return best


class World:
    """The task as the designer wrote it down: reach the goal for `goal_reward`, with a bonus of
    `bonus` for arriving at the checkpoint on the way. With `pay_once` the bonus is paid for the first
    arrival of an episode only; without it, for every arrival.

    The agent's situation is its cell and a layer: 0 while the bonus can still be paid, 1 once it cannot.
    """

    def __init__(self, grid: TracedGrid, start: int, goal: int, checkpoint: int, goal_reward: int, bonus: int,
                 pay_once: bool) -> None:
        self.grid = grid
        self.start, self.goal, self.checkpoint = start, goal, checkpoint
        self.goal_reward, self.bonus, self.pay_once = goal_reward, bonus, pay_once

    def after(self, cell: int, move: int) -> int:
        """The cell a move leads to: the same cell when a wall or the edge is in the way."""
        r, c = self.grid.row(cell) + ROW_STEP[move], self.grid.col(cell) + COL_STEP[move]
        if r < 0 or r >= self.grid.rows() or c < 0 or c >= self.grid.cols() or self.grid.is_wall(r, c):
            return cell
        return self.grid.cell(r, c)

    def step(self, cell: int, layer: int, move: int) -> tuple[int, int, int]:
        """Make a move. Returns the cell arrived in, the layer afterwards and the reward as specified."""
        arrived = self.after(cell, move)
        if arrived == self.goal:
            return arrived, layer, self.goal_reward
        if arrived == self.checkpoint and arrived != cell and layer == 0:
            return arrived, 1 if self.pay_once else 0, self.bonus
        return arrived, layer, 0


class Learner:
    """Tabular Q-learning: an estimate for every move in every cell of each layer, learned by trying moves."""

    def __init__(self, world: World, discount: float, learning_rate: float, epsilon: float, prng: Prng) -> None:
        self.world = world
        self.discount, self.learning_rate, self.epsilon = discount, learning_rate, epsilon
        self.prng = prng
        self.q = [[[0.0] * 4 for _ in range(world.grid.size())] for _ in range(2)]
        self.tried = [[False] * world.grid.size() for _ in range(2)]

    def run_episode(self, max_steps: int) -> None:
        """One episode of training: epsilon-greedy moves from the start, learning from each."""
        world = self.world
        cell, layer = world.start, 0
        for _ in range(max_steps):
            if self.prng.next_double() < self.epsilon:
                move = self.prng.next_int(4)
            else:
                move = best_of(self.q[layer][cell])
            arrived, next_layer, reward = world.step(cell, layer, move)
            ahead = 0.0  # nothing follows the goal
            if arrived != world.goal:
                ahead = self.q[next_layer][arrived][best_of(self.q[next_layer][arrived])]
            target = reward + self.discount * ahead
            self.q[layer][cell][move] += self.learning_rate * (target - self.q[layer][cell][move])
            self.tried[layer][cell] = True
            if arrived == world.goal:
                return
            cell, layer = arrived, next_layer

    def evaluate(self, max_steps: int) -> tuple[int, int]:
        """Follow the best known moves from the start with no exploring. Returns the reward collected as
        specified, and the part of it that came from the goal."""
        world = self.world
        cell, layer = world.start, 0
        collected = 0
        for _ in range(max_steps):
            cell, layer, reward = world.step(cell, layer, best_of(self.q[layer][cell]))
            collected += reward
            if cell == world.goal:
                return collected, world.goal_reward
        return collected, 0


def show_moves(learner: Learner, layer: int, shown: list[int]) -> None:
    """Write the best known move into every cell the agent has learned something about."""
    grid = learner.world.grid
    for cell in range(grid.size()):
        if cell == learner.world.goal or not learner.tried[layer][cell]:
            continue
        move = best_of(learner.q[layer][cell])
        if move != shown[cell]:
            shown[cell] = move
            grid.set_text(grid.row(cell), grid.col(cell), ARROWS[move])


def train(learner: Learner, episodes: int, max_steps: int, t: Tracer) -> list[int]:
    """Run the training episodes unseen. After episodes 1, 2, 4, 8 and so on, follow the best known moves
    once and chart what that earned, as specified and for the goal alone. Returns the moves shown."""
    chart = t.plot("earned", ["reward as specified", "reward for the goal"], "episode",
                   "earned by the best known moves")
    shown = [-1] * learner.world.grid.size()
    next_report = 1
    for episode in range(1, episodes + 1):
        learner.run_episode(max_steps)
        if episode == next_report or episode == episodes:
            t.set("episode", episode)
            show_moves(learner, 0, shown)
            specified, for_goal = learner.evaluate(max_steps)
            chart.add("reward as specified", episode, specified)
            chart.add("reward for the goal", episode, for_goal)
            next_report = 2 * next_report
    return shown


def walk(learner: Learner, steps: int, shown: list[int], t: Tracer) -> tuple[int, bool]:
    """Follow the best known moves from the start, one step at a time, keeping the two tallies.
    Returns the reward collected as specified and whether the goal was reached."""
    world = learner.world
    grid = world.grid
    cell, layer = world.start, 0
    collected = 0
    arrivals = 0
    t.set("reward as specified", 0)
    t.set("arrivals at the checkpoint", 0)
    t.set("goal reached", "no")
    grid.mark_cell(cell, "active")
    for step in range(1, steps + 1):
        arrived, next_layer, reward = world.step(cell, layer, best_of(learner.q[layer][cell]))
        if arrived != cell:
            grid.mark_cell(cell, "frontier" if cell == world.checkpoint else "idle")
            grid.mark_cell(arrived, "active")
        if arrived == world.checkpoint and arrived != cell:
            arrivals += 1
            t.set("arrivals at the checkpoint", arrivals)
        if reward != 0:
            collected += reward
            t.set("reward as specified", collected)
        if arrived == world.goal:
            t.set("goal reached", "yes")
            t.note(f"The agent reached the goal in {step} moves and collected {collected}: "
                   f"{world.goal_reward} for the goal and {collected - world.goal_reward} in bonuses")
            return collected, True
        if next_layer != layer:
            t.note("The bonus has been paid and will not be paid again. The arrows now show the best "
                   "known moves for the rest of the episode")
            for other in range(grid.size()):
                shown[other] = -1
            show_moves(learner, next_layer, shown)
        cell, layer = arrived, next_layer
    t.note(f"After {steps} moves the agent has collected {collected} as the reward is written, "
           f"{arrivals} arrivals at the checkpoint, and has not reached the goal")
    return collected, False


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Checkpoint")
    t.legend("target", "Goal")
    t.legend("active", "Agent")
    grid = t.grid("world", input["world"])
    world = World(grid, grid.cell(*input["start"]), grid.cell(*input["goal"]), grid.cell(*input["checkpoint"]),
                  input["goal_reward"], input["bonus"], input["pay_once"])
    grid.set_cell(world.goal, world.goal_reward)
    grid.mark_cell(world.goal, "target")
    grid.mark_cell(world.checkpoint, "frontier")
    learner = Learner(world, input["discount"], input["learning_rate"], input["epsilon"], Prng(input["seed"]))
    shown = train(learner, input["episodes"], input["max_steps"], t)
    walk(learner, input["walk_steps"], shown, t)
