"""Slime mould simulation: many simple agents that follow and lay a chemical trail, after Jeff Jones's
model of Physarum polycephalum.

Each agent has a position and a heading. Every step it reads the trail at three sensors, ahead and to
either side, turns towards the strongest, moves one cell forward and deposits trail where it lands.
Then the trail spreads to neighbouring cells and fades. Agents reinforce the paths other agents made,
and unused paths evaporate: a network of trails appears and then prunes itself. Food cells give off
trail of their own, which pulls the network towards them.
"""

from algoviz import Prng, TracedPlane, TracedPlot, Tracer, fmath

TAU = 6.283185307179586
HEADINGS = 16  # an agent faces one of sixteen directions, 22.5 degrees apart
TRACKED = 8  # how many of the agents are drawn as points
NEAR = 4.0  # an agent this many cells from a food cell, or closer, counts as near it
TOP_TENTH = "trail in the strongest tenth of cells"  # the chart's series
NEAR_FOOD = "agents near food"


class Colony:
    """The agents and the trail they share, in a square dish of `size` by `size` cells."""

    def __init__(self, size: int, agents: int, reach: float, spread: int, turn: int, deposit: float, decay: float,
                 sensing: bool, prng: Prng) -> None:
        self.size = size
        self.reach = reach  # how far ahead the sensors are, in cells
        self.spread = spread  # how many headings the side sensors are from straight ahead
        self.turn = turn  # how many headings an agent turns at a time
        self.deposit = deposit
        self.decay = decay
        self.sensing = sensing
        self.prng = prng
        self.dx = [fmath.cos(TAU * h / HEADINGS) for h in range(HEADINGS)]
        self.dy = [fmath.sin(TAU * h / HEADINGS) for h in range(HEADINGS)]
        self.x: list[float] = []
        self.y: list[float] = []
        self.heading: list[int] = []
        for _ in range(agents):
            x = prng.next_double() * size
            y = prng.next_double() * size
            self.x.append(x)
            self.y.append(y)
            self.heading.append(prng.next_int(HEADINGS))
        self.trail = [[0.0] * size for _ in range(size)]  # trail[row][column]; row 0 is the bottom of the dish

    def inside(self, x: float, y: float) -> bool:
        return 0.0 <= x < self.size and 0.0 <= y < self.size

    def sensed(self, i: int, heading: int) -> float:
        """The trail under agent i's sensor in the given direction; -1 where the sensor is over the edge."""
        x = self.x[i] + self.reach * self.dx[heading]
        y = self.y[i] + self.reach * self.dy[heading]
        if not self.inside(x, y):
            return -1.0
        return self.trail[int(y)][int(x)]

    def steer(self, i: int) -> int:
        """The heading agent i takes this step."""
        heading = self.heading[i]
        left = (heading + self.turn) % HEADINGS
        right = (heading + HEADINGS - self.turn) % HEADINGS
        if not self.sensing:  # a blind agent wanders: straight on, left or right at random
            choice = self.prng.next_int(3)
            return heading if choice == 0 else left if choice == 1 else right
        ahead = self.sensed(i, heading)
        to_left = self.sensed(i, (heading + self.spread) % HEADINGS)
        to_right = self.sensed(i, (heading + HEADINGS - self.spread) % HEADINGS)
        if ahead > to_left and ahead > to_right:
            return heading
        if ahead < to_left and ahead < to_right:  # stronger on both sides: pick one at random
            return left if self.prng.next_int(2) == 0 else right
        if to_left > to_right:
            return left
        if to_right > to_left:
            return right
        return heading

    def step(self, food: list[list[int]], food_amount: float) -> None:
        """Every agent senses, turns, moves and deposits, in order; then food adds trail, and the trail spreads and fades."""
        for i in range(len(self.x)):
            heading = self.steer(i)
            x = self.x[i] + self.dx[heading]
            y = self.y[i] + self.dy[heading]
            if not self.inside(x, y):  # at the wall: stay put and face a random way
                self.heading[i] = self.prng.next_int(HEADINGS)
                continue
            self.heading[i] = heading
            self.x[i] = x
            self.y[i] = y
            self.trail[int(y)][int(x)] += self.deposit
        for column, row in food:
            self.trail[row][column] += food_amount
        self.trail = self.blurred()

    def blurred(self) -> list[list[float]]:
        """Each cell becomes the average of the nine cells around it (cells beyond the edge count as empty),
        times the decay factor."""
        n = self.size
        new = [[0.0] * n for _ in range(n)]
        for r in range(n):
            for c in range(n):
                total = 0.0
                for rr in range(r - 1, r + 2):
                    for cc in range(c - 1, c + 2):
                        if 0 <= rr < n and 0 <= cc < n:
                            total += self.trail[rr][cc]
                new[r][c] = self.decay * total / 9.0
        return new

    def concentration(self) -> float:
        """The percentage of all the trail that lies in the strongest tenth of the cells."""
        values = sorted(value for row in self.trail for value in row)
        total = 0.0
        for value in values:
            total += value
        if total <= 0.0:
            return 0.0
        top = 0.0
        for k in range(len(values) // 10):
            top += values[len(values) - 1 - k]
        return 100.0 * top / total


def near_food(colony: Colony, food: list[list[int]]) -> float:
    """The percentage of the agents that are within `NEAR` cells of the centre of a food cell."""
    count = 0
    for i in range(len(colony.x)):
        close = False
        for column, row in food:
            dx = colony.x[i] - (column + 0.5)
            dy = colony.y[i] - (row + 0.5)
            if dx * dx + dy * dy <= NEAR * NEAR:
                close = True
        if close:
            count += 1
    return 100.0 * count / len(colony.x)


def show(colony: Colony, plane: TracedPlane, chart: TracedPlot, points: list[int], food: list[list[int]],
         bright: float, steps: int, t: Tracer) -> None:
    """Colour the plane by the trail, clipped at `bright` so that food does not outshine the paths."""
    t.set("step", steps)

    def shade(x: float, y: float) -> float:
        value = colony.trail[int(y)][int(x)]
        if value > bright:
            value = bright
        return int(value * 1000.0 + 0.5) / 1000.0

    plane.set_field(colony.size, colony.size, shade)
    for k in range(len(points)):
        plane.move(points[k], int(colony.x[k]), int(colony.y[k]))
    chart.add(TOP_TENTH, steps, colony.concentration())
    if food:
        chart.add(NEAR_FOOD, steps, near_food(colony, food))


def run(input: dict, t: Tracer) -> None:
    size = input["size"]
    colony = Colony(size, input["agents"], input["reach"], input["spread"], input["turn"], input["deposit"],
                    input["decay"], input["sensing"], Prng(input["seed"]))
    plane = t.plane("dish", {"x_min": 0, "x_max": size - 1, "y_min": 0, "y_max": size - 1})
    food = input["food"]
    chart = t.plot("gathering", [TOP_TENTH, NEAR_FOOD] if food else [TOP_TENTH], "step", "percent")
    t.set("agents", input["agents"])
    for column, row in food:
        plane.add(column, row, "food", "diamond")
    points = [plane.add(int(colony.x[k]), int(colony.y[k])) for k in range(min(TRACKED, input["agents"]))]
    show(colony, plane, chart, points, food, input["bright"], 0, t)
    for steps in range(1, input["steps"] + 1):
        colony.step(food, input["food_amount"])
        if steps % input["show_every"] == 0 or steps == input["steps"]:
            show(colony, plane, chart, points, food, input["bright"], steps, t)
