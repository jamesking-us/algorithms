"""Baum-Welch: learn the probabilities of a hidden Markov model from a sequence of observations alone.

Each round is one step of expectation-maximisation. The forward table holds alpha[s][t], the probability of
the first t + 1 observations ending in state s; the backward table holds beta[s][t], the probability of the
rest given state s at step t. Their product, divided by the probability of the whole sequence, is how likely
state s was at step t. Adding these up gives expected counts: how often each state started the sequence,
moved to each state, and showed each symbol. Dividing the counts by their totals gives the new model. The
probability of the observations can only go up from one round to the next.
"""

from algoviz import TracedGrid, TracedPlot, Tracer, fmath


class Model:
    """start[s], transition[r][s] and emission[s][o], kept in one table: one row per state."""

    def __init__(self, table: TracedGrid, states: int, symbols: int) -> None:
        self.table = table
        self.n = states
        self.m = symbols

    def start(self, s: int) -> float:
        return self.table.real_value(s, 0)

    def transition(self, r: int, s: int) -> float:
        return self.table.real_value(r, 1 + s)

    def emission(self, s: int, o: int) -> float:
        return self.table.real_value(s, 1 + self.n + o)


def forward(model: Model, alpha: TracedGrid, observations: list[int]) -> float:
    """alpha[s][t] = P(o_0 .. o_t, state s at t). Returns P(all observations)."""
    for s in range(model.n):
        alpha.set_real(s, 0, model.start(s) * model.emission(s, observations[0]))
    for t in range(1, len(observations)):
        for s in range(model.n):
            total = 0.0
            for r in range(model.n):
                total += alpha.real_value(r, t - 1) * model.transition(r, s)
            alpha.set_real(s, t, total * model.emission(s, observations[t]))
    likelihood = 0.0
    for s in range(model.n):
        likelihood += alpha.real_value(s, len(observations) - 1)
    return likelihood


def backward(model: Model, beta: TracedGrid, observations: list[int]) -> None:
    """beta[s][t] = P(o_t+1 .. o_T-1 | state s at t)."""
    last = len(observations) - 1
    for s in range(model.n):
        beta.set_real(s, last, 1.0)
    for t in range(last - 1, -1, -1):
        for s in range(model.n):
            total = 0.0
            for r in range(model.n):
                total += model.transition(s, r) * model.emission(r, observations[t + 1]) * beta.real_value(r, t + 1)
            beta.set_real(s, t, total)


def expected_counts(
    model: Model, alpha: TracedGrid, beta: TracedGrid, counts: TracedGrid, observations: list[int], likelihood: float
) -> None:
    """Fill the counts table, laid out like the model: expected starts, moves and emissions of each state."""
    n = model.n
    for s in range(n):
        counts.set_real(s, 0, alpha.real_value(s, 0) * beta.real_value(s, 0) / likelihood)
    for r in range(n):
        for s in range(n):
            total = 0.0  # expected number of moves r -> s: the sum over t of xi_t(r, s)
            for t in range(len(observations) - 1):
                total += (
                    alpha.real_value(r, t) * model.transition(r, s) * model.emission(s, observations[t + 1])
                    * beta.real_value(s, t + 1)
                )
            counts.set_real(r, 1 + s, total / likelihood)
    for s in range(n):
        for o in range(model.m):
            total = 0.0  # expected number of times state s shows symbol o: the sum of gamma_t(s) where o_t = o
            for t in range(len(observations)):
                if observations[t] == o:
                    total += alpha.real_value(s, t) * beta.real_value(s, t)
            counts.set_real(s, 1 + n + o, total / likelihood)


def re_estimate(model: Model, counts: TracedGrid) -> None:
    """Each part of each row of the model becomes the matching counts divided by their total."""
    n = model.n
    starts = 0.0
    for s in range(n):
        starts += counts.real_value(s, 0)
    for s in range(n):
        model.table.set_real(s, 0, counts.real_value(s, 0) / starts)
    for lo, hi in ((1, 1 + n), (1 + n, 1 + n + model.m)):
        for s in range(n):
            total = 0.0
            for c in range(lo, hi):
                total += counts.real_value(s, c)
            if total == 0.0:
                continue  # the state is never visited: keep its old probabilities
            for c in range(lo, hi):
                model.table.set_real(s, c, counts.real_value(s, c) / total)


def baum_welch(
    model: Model, alpha: TracedGrid, beta: TracedGrid, counts: TracedGrid, chart: TracedPlot, t: Tracer,
    observations: list[int], rounds: int, shown: int,
) -> float:
    """Run the rounds; show the first `shown` in full and only the log-likelihood of the others."""
    log_likelihood = 0.0
    for round in range(1, rounds + 1):
        if round > shown:
            t.pause()
        likelihood = forward(model, alpha, observations)
        log_likelihood = fmath.log(likelihood)
        t.resume()
        chart.add("log-likelihood", round - 1, log_likelihood)
        t.set("log-likelihood", log_likelihood)
        if round > shown:
            t.pause()
        backward(model, beta, observations)
        expected_counts(model, alpha, beta, counts, observations, likelihood)
        re_estimate(model, counts)
        t.resume()
        t.set("round", round)
        if round == shown and rounds > shown:
            t.note("Skipping ahead: from here on only the log-likelihood is shown")
    for r in range(model.n):  # the model as it ends up, after the rounds that were not shown
        for c in range(model.table.cols()):
            model.table.set_real(r, c, model.table.real_value(r, c))
    log_likelihood = fmath.log(forward(model, alpha, observations))
    chart.add("log-likelihood", rounds, log_likelihood)
    t.set("log-likelihood", log_likelihood)
    return log_likelihood


def run(input: dict, t: Tracer) -> None:
    states = input["states"]
    symbols = input["symbols"]
    observations = input["observations"]
    n = len(states)
    rows = list(states)
    columns = ["start"] + [f"to {states[s][0]}" for s in range(n)] + [f"shows {symbol}" for symbol in symbols]
    values = []
    for s in range(n):
        values.append([input["start"][s]] + input["transition"][s] + input["emission"][s])
    t.set("observations", " ".join(symbols[o] for o in observations))
    table = t.grid("model", {"values": values, "row_labels": rows, "col_labels": columns})
    steps = [symbols[o][0] for o in observations]
    alpha = t.table("forward", rows, steps)
    beta = t.table("backward", rows, steps)
    counts = t.table("expected counts", rows, columns)
    chart = t.plot("training", ["log-likelihood"], "round", "log P(observations)")
    baum_welch(Model(table, n, len(symbols)), alpha, beta, counts, chart, t, observations, input["rounds"], input["shown"])
