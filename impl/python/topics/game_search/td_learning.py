"""TD(0) prediction on a random walk: a walker starts in the middle of a chain and steps left or
right at random until it falls off an end, earning 1 at the right end and 0 at the left. After
every step the estimate of the state it left moves towards the reward plus the estimate of the
state it reached: the target is bootstrapped from the estimates themselves."""

from algoviz import Prng, TracedGraph, Tracer


def rate_label(rate: float) -> str:
    """A learning rate as at most two decimals, e.g. 0.1 or 0.05."""
    hundredths = int(rate * 100.0 + 0.5)
    whole, fraction = hundredths // 100, hundredths % 100
    if fraction % 10 == 0:
        return f"{whole}.{fraction // 10}"
    return f"{whole}.{fraction:02d}"


class RandomWalk:
    """Estimates of every state's value, one set per learning rate, all learning from the same walks.

    Node 0 of the chain is the left end, nodes 1 to n the states, node n + 1 the right end.
    """

    def __init__(self, chain: TracedGraph, rates: list[float], prng: Prng, t: Tracer) -> None:
        self.chain = chain
        self.rates = rates
        self.prng = prng
        self.t = t
        self.n = chain.size() - 2
        labels = [chain.label(s) for s in range(1, self.n + 1)]
        self.columns = [f"α = {rate_label(rate)}" for rate in rates]
        self.table = t.table("values", labels, ["true"] + self.columns)
        self.chart = t.plot("error", self.columns, "episode", "mean error")
        # Every estimate starts at 0.5; the ends are worth nothing once reached.
        self.value = [[0.0] + [0.5] * self.n + [0.0] for _ in rates]
        for s in range(1, self.n + 1):
            self.table.set_real(s - 1, 0, self.true_value(s))
            for k in range(len(rates)):
                self.table.set_real(s - 1, k + 1, self.value[k][s])
            chain.set_value(s, self.value[0][s])
        chain.label_edge(self.n, self.n + 1, "+1")

    def true_value(self, s: int) -> float:
        """The chance of leaving by the right end from state s: s / (n + 1)."""
        return s / (self.n + 1)

    def error(self, k: int) -> float:
        """The mean distance of the estimates for rate k from the true values."""
        total = 0.0
        for s in range(1, self.n + 1):
            total += abs(self.value[k][s] - self.true_value(s))
        return total / self.n

    def episode(self) -> int:
        """Walk from the middle to an end, updating after every step. Returns the steps taken."""
        s = (self.n + 1) // 2
        self.chain.mark_node(s, "active")
        steps = 0
        while 0 < s <= self.n:
            step = self.prng.next_int(2)
            after = s - 1 if step == 0 else s + 1
            self.chain.mark_node(s, "idle")
            self.chain.mark_node(after, "active")
            reward = 1.0 if after == self.n + 1 else 0.0
            for k in range(len(self.rates)):
                v = self.value[k]
                target = reward + v[after]  # bootstrapped: the reward plus the estimate of where the walk went
                delta = target - v[s]
                self.t.set(f"TD error, {self.columns[k]}", delta)
                v[s] += self.rates[k] * delta
                self.table.set_real(s - 1, k + 1, v[s])
            self.chain.set_value(s, self.value[0][s])
            s = after
            steps += 1
        self.chain.mark_node(s, "idle")
        for k in range(len(self.rates)):
            self.t.set(f"TD error, {self.columns[k]}", None)
        return steps

    def learn(self, episodes: int, shown: int, every: int) -> None:
        """Run the episodes. The first `shown` are recorded step by step, the rest only every
        `every` episodes, by what they changed."""
        t = self.t
        on_screen = [list(v) for v in self.value]
        for episode in range(1, episodes + 1):
            if episode <= shown:
                t.set("episode", episode)
                self.episode()
                self.plot_errors(episode)
                if episode == 1:
                    self.first_lesson()
                if episode == shown and shown < episodes:
                    t.note(f"From here on the trace skips ahead, showing the estimates every {every} episodes")
                    on_screen = [list(v) for v in self.value]
                    t.pause()  # the episodes run on, but their steps are not recorded
            else:
                self.episode()
                if episode % every == 0 or episode == episodes:
                    t.resume()
                    t.set("episode", episode)
                    self.show_changes(on_screen)
                    self.plot_errors(episode)
                    on_screen = [list(v) for v in self.value]
                    t.pause()
        t.resume()

    def first_lesson(self) -> None:
        """After the first episode, say which estimates moved, if only one did."""
        changed = [s for s in range(1, self.n + 1) if self.value[0][s] != 0.5]
        if len(changed) == 1:
            self.t.note(
                f"Only {self.chain.label(changed[0])} changed: with every estimate at 0.5 and no reward on the way, "
                "the TD error is 0 until the walk reaches an end"
            )

    def plot_errors(self, episode: int) -> None:
        for k in range(len(self.rates)):
            self.chart.add(self.columns[k], episode, self.error(k))

    def show_changes(self, on_screen: list[list[float]]) -> None:
        """Bring the table and the chain up to date, given the estimates they showed last."""
        for s in range(1, self.n + 1):
            for k in range(len(self.rates)):
                if self.value[k][s] != on_screen[k][s]:
                    self.table.set_real(s - 1, k + 1, self.value[k][s])
            if self.value[0][s] != on_screen[0][s]:
                self.chain.set_value(s, self.value[0][s])


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Walker")
    chain = t.graph("chain", input["chain"])
    walk = RandomWalk(chain, input["rates"], Prng(input["seed"]), t)
    walk.learn(input["episodes"], input["shown"], input["every"])
