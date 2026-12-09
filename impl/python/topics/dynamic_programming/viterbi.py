"""The Viterbi algorithm: the most likely sequence of hidden states behind a sequence of observations."""

from algoviz import Tracer


def viterbi(
    states: list[str],
    symbols: list[str],
    start: list[int],
    transition: list[list[int]],
    emission: list[list[int]],
    observations: list[int],
    t: Tracer,
) -> tuple[int, list[int]]:
    """Return the cost of the cheapest sequence of states that explains the observations, and that sequence.

    Every number in the model is a cost: the negative logarithm of a probability, scaled and rounded to a
    whole number. Adding costs multiplies probabilities, so the cheapest sequence is the most likely one.
    start[s] is the cost of beginning in state s, transition[r][s] of moving from r to s, and emission[s][o]
    of seeing symbol o while in state s. There must be at least one observation.
    """
    n, steps = len(states), len(observations)
    t.set("observations", " ".join(symbols[o] for o in observations))
    row_labels = [f"{s} {states[s][0]}" for s in range(n)]  # tiles are narrow: a number and an initial
    col_labels = [symbols[o][0] for o in observations]
    cost = t.table("cost", row_labels, col_labels)  # cost[s][k]: the cheapest way to be in state s at step k
    source = t.table("from", row_labels, col_labels)  # from[s][k]: the state before s on that cheapest way
    for s in range(n):
        cost.set(s, 0, start[s] + emission[s][observations[0]])

    for k in range(1, steps):
        for s in range(n):
            best, best_from = -1, 0
            for r in range(n):  # the cheapest way to arrive in s: through which state r?
                arrive = cost.get(r, k - 1) + transition[r][s]
                if best == -1 or arrive < best:  # on a tie the earlier state stays
                    best, best_from = arrive, r
            cost.set(s, k, best + emission[s][observations[k]])
            source.set(s, k, best_from)

    # The cheapest cell of the last column ends the best sequence.
    last = 0
    total = cost.get(0, steps - 1)
    for s in range(1, n):
        ending = cost.get(s, steps - 1)
        if ending < total:
            last, total = s, ending
    t.set("total cost", total)

    # Walk back along the from-table: each cell names the state before it.
    path = [0] * steps
    state = last
    for k in range(steps - 1, -1, -1):
        path[k] = state
        cost.mark(state, k, "path")
        if k > 0:
            state = source.get(state, k)
    t.set("states", " ".join(states[s] for s in path))
    return total, path


def run(input: dict, t: Tracer) -> None:
    viterbi(
        input["states"],
        input["symbols"],
        input["start"],
        input["transition"],
        input["emission"],
        input["observations"],
        t,
    )
