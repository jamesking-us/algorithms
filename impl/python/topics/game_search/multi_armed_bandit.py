"""Multi-armed bandits: share pulls between slot machines so as to win often while still finding the best one."""

from algoviz import Prng, Tracer, fmath

# The columns of the table.
RATE, PULLS, WINS, ESTIMATE, BOUND = 0, 1, 2, 3, 4


def square_root(value: float) -> float:
    """The square root by Newton's iteration, written out so that every language computes the same digits.
    In your own code, call the library's sqrt."""
    if value <= 0.0:
        return 0.0
    root = (value + 1.0) / 2.0  # never below the true root
    for _ in range(40):
        root = (root + value / root) / 2.0
    return root


class Bandit:
    """Arms that pay 1 with a fixed chance each, unknown to the player, and 0 otherwise."""

    def __init__(self, rates: list[float], strategy: str, epsilon: float, prng: Prng, t: Tracer) -> None:
        self.rates = rates
        self.strategy = strategy
        self.epsilon = epsilon
        self.prng = prng
        self.t = t
        self.pulls = [0] * len(rates)
        self.wins = [0] * len(rates)
        self.estimate = [0.0] * len(rates)
        self.bound = [0.0] * len(rates)
        self.total = 0  # pulls so far, over all arms
        columns = ["true rate", "pulls", "wins", "estimate"]
        if strategy == "ucb1":
            columns.append("bound")
        self.table = t.table("arms", [chr(ord("A") + arm) for arm in range(len(rates))], columns)
        for arm in range(len(rates)):
            self.table.set_real(arm, RATE, rates[arm])

    def best_estimate(self) -> int:
        """The arm with the highest estimate, the first of them if several are equal."""
        best = 0
        for arm in range(1, len(self.rates)):
            if self.estimate[arm] > self.estimate[best]:
                best = arm
        return best

    def choose_epsilon_greedy(self) -> int:
        """Usually the arm that has paid best so far; with chance epsilon, any arm at random."""
        if self.prng.next_double() < self.epsilon:
            self.t.note("A random arm this time, to explore")
            return self.prng.next_int(len(self.rates))
        return self.best_estimate()

    def choose_ucb1(self) -> int:
        """Every arm once; then the arm whose estimate plus uncertainty bonus is highest.

        The bonus sqrt(2 ln n / pulls) is large for an arm that has been tried rarely, and it
        shrinks as the arm is tried, so no arm is given up on for good.
        """
        for arm in range(len(self.rates)):
            if self.pulls[arm] == 0:
                return arm
        best = 0
        for arm in range(len(self.rates)):
            bonus = square_root(2.0 * fmath.log(float(self.total)) / self.pulls[arm])
            self.bound[arm] = self.estimate[arm] + bonus
            self.table.set_real(arm, BOUND, self.bound[arm])
            if self.bound[arm] > self.bound[best]:
                best = arm
        return best

    def pull(self) -> int:
        """Choose an arm, pull it and learn from what it paid. Returns the arm."""
        arm = self.choose_ucb1() if self.strategy == "ucb1" else self.choose_epsilon_greedy()
        self.table.mark(arm, ESTIMATE, "active")
        won = self.prng.next_double() < self.rates[arm]
        self.total += 1
        self.pulls[arm] += 1
        self.table.set(arm, PULLS, self.pulls[arm])
        if won:
            self.wins[arm] += 1
            self.table.set(arm, WINS, self.wins[arm])
        self.estimate[arm] = self.wins[arm] / self.pulls[arm]
        self.table.set_real(arm, ESTIMATE, self.estimate[arm])
        self.table.mark(arm, ESTIMATE, "idle")
        return arm

    def show(self, shown_pulls: list[int], shown_wins: list[int], shown_bound: list[float]) -> None:
        """Bring the table up to date, given what it showed last."""
        for arm in range(len(self.rates)):
            if self.pulls[arm] != shown_pulls[arm]:
                self.table.set(arm, PULLS, self.pulls[arm])
                self.table.set_real(arm, ESTIMATE, self.estimate[arm])
            if self.wins[arm] != shown_wins[arm]:
                self.table.set(arm, WINS, self.wins[arm])
            if self.strategy == "ucb1" and self.bound[arm] != shown_bound[arm]:
                self.table.set_real(arm, BOUND, self.bound[arm])


def play(rates: list[float], strategy: str, epsilon: float, pulls: int, shown: int, seed: int, t: Tracer) -> list[int]:
    """Pull `pulls` times. The first `shown` pulls are shown one by one, then the table is brought up to
    date after 25, 50, 100 pulls and so on, and the regret is plotted every ten pulls.

    Regret is what was lost against always pulling the best arm: the best rate minus the rate of
    the arm pulled, added up. Returns how often each arm was pulled.
    """
    bandit = Bandit(rates, strategy, epsilon, Prng(seed), t)
    chart = t.plot("regret", ["regret"], "pulls", "regret")
    best = 0
    for arm in range(1, len(rates)):
        if rates[arm] > rates[best]:
            best = arm
    regret = 0.0
    next_report = 25
    shown_pulls, shown_wins, shown_bound = list(bandit.pulls), list(bandit.wins), list(bandit.bound)
    if shown == 0:
        t.pause()
    for n in range(1, pulls + 1):
        arm = bandit.pull()
        regret += rates[best] - rates[arm]
        if n <= shown:
            t.set("pulls", n)
        t.resume()  # if it was paused: what follows is recorded
        if n % 10 == 0:
            chart.add("regret", n, regret)
        if n > shown and (n >= next_report or n == pulls):
            t.set("pulls", n)
            bandit.show(shown_pulls, shown_wins, shown_bound)
            shown_pulls, shown_wins, shown_bound = list(bandit.pulls), list(bandit.wins), list(bandit.bound)
            while next_report <= n:
                next_report = 2 * next_report
        if n == shown:
            t.note("From here on the table is brought up to date after 25, 50, 100 pulls and so on")
            shown_pulls, shown_wins, shown_bound = list(bandit.pulls), list(bandit.wins), list(bandit.bound)
        if n >= shown:
            t.pause()  # the next pull runs, but is not recorded step by step
    t.resume()
    t.note(
        f"After {pulls} pulls the best arm, {chr(ord('A') + best)}, had {bandit.pulls[best]} of them. "
        f"Expected winnings lost to the other arms: {regret_text(regret)}"
    )
    return bandit.pulls


def regret_text(regret: float) -> str:
    """The regret to one decimal place."""
    tenths = int(regret * 10.0 + 0.5)
    return f"{tenths // 10}.{tenths % 10}"


def run(input: dict, t: Tracer) -> None:
    play(input["arms"], input["strategy"], input["epsilon"], input["pulls"], input["shown_pulls"], input["seed"], t)
