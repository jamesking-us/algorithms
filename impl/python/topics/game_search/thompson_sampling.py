"""Thompson sampling: run an A/B test by keeping a Beta distribution over each variant's unknown success
rate, drawing one sample from each, showing the next visitor the variant whose draw is highest, and
updating that variant's distribution with what the visitor did."""

from algoviz import Prng, TracedPlane, Tracer, fmath

STATES = ["target", "frontier", "path", "visited"]  # how the curves of variants A, B, C, D are drawn
SAMPLES = 40  # each curve is drawn through SAMPLES + 1 points


def beta_draw(wins: int, losses: int, prng: Prng) -> float:
    """A sample from Beta(wins + 1, losses + 1), the belief about a rate after that many wins and losses.

    A sum of k exponential waits is a Gamma(k) sample, and X / (X + Y) for X ~ Gamma(a) and Y ~ Gamma(b) is
    a Beta(a, b) sample. An exponential wait is -log of a uniform number. This works for whole-number
    parameters, which is all a count of wins and losses can give.
    """
    x = 0.0
    for _ in range(wins + 1):
        x -= fmath.log(1.0 - prng.next_double())
    y = 0.0
    for _ in range(losses + 1):
        y -= fmath.log(1.0 - prng.next_double())
    return x / (x + y)


def beta_density(wins: int, losses: int, rate: float) -> float:
    """The density of Beta(wins + 1, losses + 1) at a rate: proportional to rate^wins * (1 - rate)^losses,
    scaled by (wins + losses + 1)! / (wins! losses!). Computed through logarithms so nothing overflows."""
    if rate <= 0.0:
        return float(losses + 1) if wins == 0 else 0.0
    if rate >= 1.0:
        return float(wins + 1) if losses == 0 else 0.0
    log_density = fmath.log(float(wins + losses + 1))
    for k in range(1, wins + 1):  # the binomial coefficient, one factor at a time
        log_density += fmath.log(float(losses + k)) - fmath.log(float(k))
    log_density += wins * fmath.log(rate) + losses * fmath.log(1.0 - rate)
    return fmath.exp(log_density)


def curve(wins: int, losses: int) -> list[tuple[float, float]]:
    """The belief about one variant as a line across the plane, scaled so that its peak is at height 1."""
    heights = [beta_density(wins, losses, k / SAMPLES) for k in range(SAMPLES + 1)]
    peak = 0.0
    for height in heights:
        if height > peak:
            peak = height
    return [(k / SAMPLES, heights[k] / peak) for k in range(SAMPLES + 1)]


class Experiment:
    """Variants of a page with unknown success rates, and what has been seen of each so far."""

    def __init__(self, rates: list[float], strategy: str, prng: Prng, plane: TracedPlane, t: Tracer) -> None:
        self.rates = rates
        self.strategy = strategy
        self.prng = prng
        self.plane = plane
        self.t = t
        self.wins = [0] * len(rates)
        self.losses = [0] * len(rates)
        self.shown = 0  # visitors so far
        self.traffic = t.array("traffic", [0] * len(rates))
        self.markers = []  # one point per variant, moved to each draw
        self.draws = [0.5] * len(rates)  # the latest draw for each variant
        self.winner = 0  # the variant whose latest draw was highest
        for variant in range(len(rates)):
            name = chr(ord("A") + variant)
            t.legend(STATES[variant], f"Variant {name}")
            self.traffic.pointer(name, variant)
            # The true rate, which the algorithm never sees. Each variant's dot sits a little higher.
            truth = plane.add(rates[variant], 1.1 + 0.1 * variant, f"{name} is really {percent(rates[variant])}%")
            plane.mark(truth, STATES[variant])
            plane.path(name, curve(0, 0), False, STATES[variant])
            if strategy == "thompson":
                marker = plane.add(0.5, 0.0, name, "diamond")
                plane.mark(marker, STATES[variant])
                self.markers.append(marker)

    def choose(self) -> int:
        """Thompson sampling draws a rate for every variant from its belief and takes the highest draw.
        The even split takes the variants in turn."""
        if self.strategy == "split":
            return self.shown % len(self.rates)
        self.winner = 0
        for variant in range(len(self.rates)):
            self.draws[variant] = beta_draw(self.wins[variant], self.losses[variant], self.prng)
            self.plane.move(self.markers[variant], self.draws[variant], 0.0)
            if self.draws[variant] > self.draws[self.winner]:
                self.winner = variant
        self.plane.probe(self.markers[self.winner])
        return self.winner

    def show_visitor(self) -> int:
        """Choose a variant, show it to one visitor and update the belief about it. Returns the variant."""
        variant = self.choose()
        converted = self.prng.next_double() < self.rates[variant]
        self.shown += 1
        if converted:
            self.wins[variant] += 1
        else:
            self.losses[variant] += 1
        self.traffic.set(variant, self.wins[variant] + self.losses[variant])
        self.plane.path(chr(ord("A") + variant), curve(self.wins[variant], self.losses[variant]), False,
                        STATES[variant])
        return variant

    def redraw(self, drawn: list[int]) -> None:
        """Bring the latest draws, the bars and the curves up to date, given the traffic the bars showed last."""
        if self.strategy == "thompson":
            for variant in range(len(self.rates)):
                self.plane.move(self.markers[variant], self.draws[variant], 0.0)
            self.plane.probe(self.markers[self.winner])
        for variant in range(len(self.rates)):
            visitors = self.wins[variant] + self.losses[variant]
            if visitors != drawn[variant]:
                drawn[variant] = visitors
                self.traffic.set(variant, visitors)
                self.plane.path(chr(ord("A") + variant), curve(self.wins[variant], self.losses[variant]), False,
                                STATES[variant])


def percent(rate: float) -> int:
    """A rate as a whole number of percent, rounded to the nearest."""
    return int(rate * 100.0 + 0.5)


def one_place(value: float) -> str:
    """A non-negative number to one decimal place."""
    tenths = int(value * 10.0 + 0.5)
    return f"{tenths // 10}.{tenths % 10}"


def run_test(rates: list[float], strategy: str, visitors: int, shown_one_by_one: int, report_every: int,
             seed: int, plane: TracedPlane, t: Tracer) -> list[int]:
    """Show the page to `visitors` people. The first few are traced one by one; after that the picture is
    brought up to date every `report_every` visitors. Regret is the conversions lost, in expectation,
    against showing everyone the best variant. Returns how many visitors each variant got."""
    experiment = Experiment(rates, strategy, Prng(seed), plane, t)
    name = "even split" if strategy == "split" else "Thompson sampling"
    chart = t.plot("regret", ["even split"] if strategy == "split" else [name, "even split"], "visitors",
                   "conversions lost")
    best = 0
    for variant in range(1, len(rates)):
        if rates[variant] > rates[best]:
            best = variant
    regret = 0.0
    split_regret = 0.0  # what taking the variants in turn would have lost by now
    drawn = [0] * len(rates)
    if shown_one_by_one == 0:
        t.pause()
    for visitor in range(1, visitors + 1):
        if visitor <= shown_one_by_one:
            t.set("visitor", visitor)
        variant = experiment.show_visitor()
        regret += rates[best] - rates[variant]
        split_regret += rates[best] - rates[(visitor - 1) % len(rates)]
        t.resume()  # if it was paused: what follows is recorded
        if visitor == shown_one_by_one and visitor < visitors:
            t.note(f"Later visitors are handled the same way. From here on the picture is brought up to date "
                   f"every {report_every} visitors")
            for other in range(len(rates)):
                drawn[other] = experiment.wins[other] + experiment.losses[other]
        if visitor % report_every == 0 or visitor == visitors:
            if visitor > shown_one_by_one:
                t.set("visitor", visitor)
                experiment.redraw(drawn)
            chart.add(name, visitor, regret)
            if strategy != "split":
                chart.add("even split", visitor, split_regret)
        if visitor >= shown_one_by_one and visitor < visitors:
            t.pause()  # the next visitor is handled, but not recorded step by step
    share = percent((experiment.wins[best] + experiment.losses[best]) / visitors)
    t.note(f"{name}: the best variant, {chr(ord('A') + best)}, was shown to {share}% of the {visitors} "
           f"visitors. Conversions lost to the other variants, in expectation: {one_place(regret)}")
    return [experiment.wins[variant] + experiment.losses[variant] for variant in range(len(rates))]


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("beliefs", input["plane"])
    run_test(input["rates"], input["strategy"], input["visitors"], input["shown"], input["report_every"],
             input["seed"], plane, t)
