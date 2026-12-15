"""Low-rank adaptation (LoRA): leave a trained weight matrix W frozen and learn a small correction B·A beside it.

The adapted layer computes (W + B·A)·x. Only the thin matrices B (outputs x rank) and A (rank x inputs)
are trained, by gradient descent on a small regression task whose targets come from W plus a wanted
change; W itself is never written.
"""

from algoviz import Prng, TracedGrid, TracedPlot, Tracer


def times(matrix: list[list[float]], x: list[float]) -> list[float]:
    """The matrix applied to a vector."""
    result = []
    for row in matrix:
        total = 0.0
        for j in range(len(x)):
            total += row[j] * x[j]
        result.append(total)
    return result


def product(b: list[list[float]], a: list[list[float]]) -> list[list[float]]:
    """The update B·A as a full matrix: every row of B against every column of A."""
    result = []
    for i in range(len(b)):
        row = []
        for j in range(len(a[0])):
            total = 0.0
            for k in range(len(a)):
                total += b[i][k] * a[k][j]
            row.append(total)
        result.append(row)
    return result


class Adapter:
    """The frozen matrix W and the trainable pair B, A. B starts at zero, so the update B·A starts at zero too."""

    def __init__(self, frozen: list[list[float]], rank: int, prng: Prng) -> None:
        self.frozen = frozen
        outputs = len(frozen)
        inputs = len(frozen[0])
        self.a = [[(prng.next_double() - 0.5) * 0.6 for _ in range(inputs)] for _ in range(rank)]
        self.b = [[0.0] * rank for _ in range(outputs)]

    def forward(self, x: list[float]) -> tuple[list[float], list[float]]:
        """The layer's output W·x + B·(A·x), and A·x, which the slopes need."""
        squeezed = times(self.a, x)
        base = times(self.frozen, x)
        extra = times(self.b, squeezed)
        return [base[i] + extra[i] for i in range(len(base))], squeezed

    def loss(self, xs: list[list[float]], ys: list[list[float]]) -> float:
        """Half the squared error, averaged over the examples."""
        total = 0.0
        for n in range(len(xs)):
            out, _ = self.forward(xs[n])
            for i in range(len(out)):
                total += (out[i] - ys[n][i]) * (out[i] - ys[n][i])
        return total / (2 * len(xs))

    def step(self, xs: list[list[float]], ys: list[list[float]], rate: float) -> None:
        """One step of gradient descent on A and B. No slope is computed for W: it is frozen."""
        rank = len(self.a)
        slope_a = [[0.0] * len(self.a[0]) for _ in range(rank)]
        slope_b = [[0.0] * rank for _ in range(len(self.b))]
        for n in range(len(xs)):
            out, squeezed = self.forward(xs[n])
            error = [out[i] - ys[n][i] for i in range(len(out))]
            for i in range(len(error)):
                for k in range(rank):
                    slope_b[i][k] += error[i] * squeezed[k]
            for k in range(rank):
                back = 0.0  # the error as seen through column k of B
                for i in range(len(error)):
                    back += self.b[i][k] * error[i]
                for j in range(len(xs[n])):
                    slope_a[k][j] += back * xs[n][j]
        for k in range(rank):
            for j in range(len(self.a[k])):
                self.a[k][j] -= rate * slope_a[k][j] / len(xs)
        for i in range(len(self.b)):
            for k in range(rank):
                self.b[i][k] -= rate * slope_b[i][k] / len(xs)


def numbered(count: int) -> list[str]:
    """The labels 1, 2, ... for the rows or columns of a table."""
    return [str(k + 1) for k in range(count)]


def show(table: TracedGrid, values: list[list[float]]) -> None:
    for r in range(len(values)):
        for c in range(len(values[r])):
            table.set_real(r, c, values[r][c])


def run(input: dict, t: Tracer) -> None:
    frozen_table = t.grid("W (frozen)", input["frozen"])
    wanted_table = t.grid("wanted change", input["wanted"])
    outputs = frozen_table.rows()
    inputs = frozen_table.cols()
    frozen = [[frozen_table.real_value(r, c) for c in range(inputs)] for r in range(outputs)]
    wanted = [[wanted_table.real_value(r, c) for c in range(inputs)] for r in range(outputs)]
    rank = input["rank"]
    prng = Prng(input["seed"])
    model = Adapter(frozen, rank, prng)

    # The task: examples whose targets come from the matrix the fine-tuning should reach, W + the wanted change.
    goal = [[frozen[r][c] + wanted[r][c] for c in range(inputs)] for r in range(outputs)]
    xs = [[prng.next_double() * 2.0 - 1.0 for _ in range(inputs)] for _ in range(input["examples"])]
    ys = [times(goal, x) for x in xs]

    update_table = t.table("B·A", numbered(outputs), numbered(inputs))
    b_table = t.table("B", numbered(outputs), numbered(rank))
    a_table = t.table("A", numbered(rank), numbered(inputs))
    chart = t.plot("loss", ["loss"], "epoch", "half mean squared error")
    t.set("numbers in W", outputs * inputs)
    t.set("numbers trained", rank * (outputs + inputs))
    show(b_table, model.b)
    show(a_table, model.a)
    show(update_table, product(model.b, model.a))

    epochs = input["epochs"]
    every = input["every"]
    plot_every = input["plot_every"]
    rate = input["learning_rate"]
    for epoch in range(1, epochs + 1):
        if (epoch - 1) % plot_every == 0:
            chart.add("loss", epoch - 1, model.loss(xs, ys))
        model.step(xs, ys, rate)
        if epoch % every == 0 or epoch == epochs:
            t.set("epoch", epoch)
            show(b_table, model.b)
            show(a_table, model.a)
            show(update_table, product(model.b, model.a))
    final = model.loss(xs, ys)
    chart.add("loss", epochs, final)
    t.set("loss", final)
    gap = 0.0  # the largest difference between the learned update and the wanted change
    learned = product(model.b, model.a)
    for r in range(outputs):
        for c in range(inputs):
            gap = max(gap, abs(learned[r][c] - wanted[r][c]))
    t.set("largest gap", gap)
    if gap < 0.05:
        t.note(f"B·A matches the wanted change with {rank * (outputs + inputs)} trained numbers; W's {outputs * inputs} were never written")
    else:
        t.note(f"Rank {rank} cannot reach the wanted change: the loss has stopped falling above zero")
