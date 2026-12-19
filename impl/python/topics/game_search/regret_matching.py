"""Regret matching: two players learn a zero-sum game by playing it repeatedly against each other.

After each round a player asks, for every action: how much better would I have done had I played that instead?
These regrets are added up. The next strategy plays each action in proportion to its positive total regret (and
uniformly when no regret is positive). The strategy of the moment keeps chasing the other player and cycles, but the
average of the strategies played converges to a Nash equilibrium. Against a fixed opponent it finds the best reply.
"""

from algoviz import Prng, TracedArray, TracedGrid, TracedPlot, Tracer


class Learner:
    """A player's cumulative regrets and the sum of the strategies it has played."""

    def __init__(self, actions: int) -> None:
        self.regrets = [0] * actions
        self.strategy_sum = [0.0] * actions

    def strategy(self) -> list[float]:
        """Each action in proportion to its positive regret; uniform when no regret is positive."""
        positive = 0
        for r in self.regrets:
            if r > 0:
                positive += r
        if positive == 0:
            return [1.0 / len(self.regrets)] * len(self.regrets)
        return [(r if r > 0 else 0) / positive for r in self.regrets]

    def choose(self, prng: Prng) -> int:
        """Draw an action from the current strategy, in whole numbers: a ticket for each unit of positive regret."""
        positive = 0
        for r in self.regrets:
            if r > 0:
                positive += r
        if positive == 0:
            return prng.next_int(len(self.regrets))
        ticket = prng.next_int(positive)
        for a in range(len(self.regrets)):
            if self.regrets[a] > 0:
                if ticket < self.regrets[a]:
                    return a
                ticket -= self.regrets[a]
        return len(self.regrets) - 1

    def average(self, rounds: int) -> list[float]:
        return [s / rounds for s in self.strategy_sum]


def fixed_choice(prng: Prng, weights: list[int]) -> int:
    """An action drawn with probability proportional to its weight."""
    total = 0
    for w in weights:
        total += w
    ticket = prng.next_int(total)
    for a in range(len(weights)):
        if ticket < weights[a]:
            return a
        ticket -= weights[a]
    return len(weights) - 1


def equilibrium(payoff: list[list[int]]) -> list[float]:
    """The first player's fully mixed equilibrium strategy, if there is one: the x with x·A equal in every column
    (the second player is then indifferent) and summing to 1. Solved by Gaussian elimination; an empty list if the
    system is singular or the answer has a negative entry."""
    n = len(payoff)
    rows = []
    for j in range(n):
        rows.append([float(payoff[i][j]) for i in range(n)] + [-1.0, 0.0])
    rows.append([1.0] * n + [0.0, 1.0])
    size = n + 1
    for col in range(size):
        pivot = col
        for r in range(col + 1, size):
            if abs(rows[r][col]) > abs(rows[pivot][col]):
                pivot = r
        if abs(rows[pivot][col]) < 1e-12:
            return []
        rows[col], rows[pivot] = rows[pivot], rows[col]
        for r in range(size):
            if r != col:
                factor = rows[r][col] / rows[col][col]
                for c in range(col, size + 1):
                    rows[r][c] -= factor * rows[col][c]
    x = [rows[i][size] / rows[i][i] for i in range(n)]
    for p in x:
        if p < -1e-9:
            return []
    return x


def percent(p: float) -> int:
    return int(p * 100.0 + 0.5)


class Board:
    """What is on screen: each learner's regrets, the strategies table and the first player's average strategy."""

    def __init__(self, t: Tracer, names: list[str], learners: int) -> None:
        self.t = t
        self.names = names
        self.bars: list[TracedArray] = []
        for p in range(learners):
            self.bars.append(t.labelled_array(f"player {p + 1} regrets", [0] * len(names), names))
        self.table: TracedGrid = t.table("strategies", ["P1 now", "P1 average", "P2 now", "P2 average"], names)
        self.chart: TracedPlot = t.plot("player 1 strategy", [f"{n} average" for n in names] + [f"{names[0]} now"],
                                        "round", "probability", y_range=(0, 1))

    def show(self, players: list[Learner], fixed: list[float], rounds: int) -> None:
        self.t.set("round", rounds)
        for p in range(len(self.bars)):
            for a in range(len(self.names)):
                self.bars[p].set(a, players[p].regrets[a])
        for p in range(2):
            now = players[p].strategy() if p < len(players) else fixed
            average = players[p].average(rounds) if p < len(players) else fixed
            for a in range(len(self.names)):
                self.table.set(2 * p, a, percent(now[a]))
                self.table.set(2 * p + 1, a, percent(average[a]))
        self.plot(players, rounds)

    def plot(self, players: list[Learner], rounds: int) -> None:
        """Add player 1's average strategy and its current chance of rock to the chart."""
        average = players[0].average(rounds)
        for a in range(len(self.names)):
            self.chart.add(f"{self.names[a]} average", rounds, average[a])
        self.chart.add(f"{self.names[0]} now", rounds, players[0].strategy()[0])


def run(input: dict, t: Tracer) -> None:
    prng = Prng(input["seed"])
    names = input["actions"]
    payoff = input["payoff"]  # payoff[a][b]: what player 1 wins when it plays a and player 2 plays b
    n = len(names)
    weights = input["opponent"]  # None: player 2 learns too; otherwise its fixed mix of actions
    learners = 2 if weights is None else 1
    fixed = []
    if weights is not None:
        total = 0
        for w in weights:
            total += w
        fixed = [w / total for w in weights]
    players = [Learner(n) for _ in range(learners)]
    board = Board(t, names, learners)
    t.legend("done", "Best reply")
    t.legend("target", "Played this round")

    if learners == 2:
        target = equilibrium(payoff)
        same = True
        for a in range(1, len(target)):
            if abs(target[a] - target[0]) > 1e-9:
                same = False
        if len(target) > 0 and same:
            board.chart.reference("equilibrium, every action", target[0])
        else:
            for a in range(len(target)):
                board.chart.reference(f"{names[a]} at equilibrium", target[a])
        t.note("Both players start with no regrets and play uniformly at random")
    else:
        mix = ", ".join(f"{names[a]} {percent(fixed[a])}%" for a in range(n))
        t.note(f"Player 2 does not learn: it always plays {mix}")

    rounds = input["rounds"]
    detail = input["detail"]
    every = input["every"]
    board_every = input["board_every"]
    for r in range(1, rounds + 1):
        strategies = [players[p].strategy() for p in range(learners)]
        first = players[0].choose(prng)
        second = players[1].choose(prng) if learners == 2 else fixed_choice(prng, weights)
        # Regret of each action: what it would have won against what the other player did, minus what was won.
        for a in range(n):
            players[0].regrets[a] += payoff[a][second] - payoff[first][second]
        if learners == 2:
            for b in range(n):
                players[1].regrets[b] += payoff[first][second] - payoff[first][b]
        for p in range(learners):
            for a in range(n):
                players[p].strategy_sum[a] += strategies[p][a]
        if r <= detail:
            t.note(f"Round {r}: player 1 plays {names[first]}, player 2 plays {names[second]}; player 1 wins {payoff[first][second]}")
            board.table.mark(0, first, "target")
            board.table.mark(2, second, "target")
            board.show(players, fixed, r)
            board.table.mark(0, first, "idle")
            board.table.mark(2, second, "idle")
        elif r % board_every == 0 or r == rounds:
            board.show(players, fixed, r)
        elif r % every == 0:
            board.plot(players, r)
        if r == detail:
            t.note(f"From here on the chart gets a point every {every} rounds, and the regrets and table are shown every {board_every}")

    average = players[0].average(rounds)
    if learners == 1:
        best = 0
        best_value = 0.0
        for a in range(n):
            value = 0.0
            for b in range(n):
                value += fixed[b] * payoff[a][b]
            if a == 0 or value > best_value:
                best = a
                best_value = value
        board.table.mark(1, best, "done")
        t.note(f"Against this fixed mix the best reply is {names[best]}; regret matching plays it {percent(average[best])}% of the time on average, and the regrets of the other actions keep falling")
    else:
        shares = ", ".join(f"{names[a]} {percent(average[a])}%" for a in range(n))
        balance = equilibrium(payoff)
        gap = 0
        for a in range(len(balance)):
            off = percent(average[a]) - percent(balance[a])
            gap = max(gap, off if off >= 0 else -off)
        if len(balance) > 0 and gap <= 5:
            aim = ", ".join(f"{names[a]} {percent(balance[a])}%" for a in range(n))
            t.note(f"After {rounds} rounds player 1's average strategy is {shares}; the equilibrium is {aim}. The strategy of the moment still swings from one action to another")
        else:
            t.note(f"After {rounds} rounds player 1's average strategy is {shares}; the strategy of the moment still swings from one action to another")
