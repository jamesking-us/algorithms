"""Matrix factorization: learn a few numbers per user and per item whose products reproduce the known ratings, then use them to fill the gaps.

Each user u gets a vector p_u and each item i a vector q_i, both of length k. The predicted rating is the dot
product p_u . q_i. Stochastic gradient descent visits the known ratings one at a time, in a random order
each epoch, and nudges both vectors to shrink the error e = r - p_u . q_i, with a small penalty on their size
so that they do not grow to fit noise:

    p_u += rate * (e * q_i - penalty * p_u)        q_i += rate * (e * p_u - penalty * q_i)

The gaps are never trained on. Their predictions come for free, from vectors shaped by the other ratings.
"""

from algoviz import Prng, TracedGrid, TracedPlot, Tracer


def predict(users: TracedGrid, items: TracedGrid, u: int, i: int) -> float:
    """p_u . q_i, untraced."""
    total = 0.0
    for f in range(users.cols()):
        total += users.real_value(u, f) * items.real_value(i, f)
    return total


def sgd_step(users: TracedGrid, items: TracedGrid, u: int, i: int, rating: float, rate: float, penalty: float) -> float:
    """One update from one known rating; returns the error before it."""
    error = rating - predict(users, items, u, i)
    for f in range(users.cols()):
        p = users.real_value(u, f)
        q = items.real_value(i, f)
        users.set_real(u, f, p + rate * (error * q - penalty * p))
        items.set_real(i, f, q + rate * (error * p - penalty * q))
    return error


def mean_squared_error(users: TracedGrid, items: TracedGrid, known: list[tuple[int, int, float]]) -> float:
    total = 0.0
    for u, i, rating in known:
        e = rating - predict(users, items, u, i)
        total += e * e
    return total / len(known)


def fill_gaps(ratings: TracedGrid, users: TracedGrid, items: TracedGrid, gaps: list[tuple[int, int]]) -> None:
    """Write the prediction into every cell that had no rating."""
    for u, i in gaps:
        ratings.set_real(u, i, predict(users, items, u, i))


def factorize(
    ratings: TracedGrid, users: TracedGrid, items: TracedGrid, chart: TracedPlot, t: Tracer, prng: Prng,
    epochs: int, every: int, rate: float, penalty: float,
) -> float:
    """Train on the known ratings for a number of epochs.

    The first epoch is shown in full; after that the error is plotted every epoch, and the tables are brought
    up to date every `every` epochs and at the end.
    """
    known = []
    gaps = []
    for u in range(ratings.rows()):
        for i in range(ratings.cols()):
            if ratings.value(u, i) != 0:
                known.append((u, i, ratings.real_value(u, i)))
            else:
                gaps.append((u, i))
    for u, i in gaps:
        ratings.mark(u, i, "frontier")
    chart.add("mean squared error", 0, mean_squared_error(users, items, known))
    order = list(range(len(known)))
    for epoch in range(1, epochs + 1):
        if epoch > 1:
            t.pause()
        prng.shuffle(order)
        for k in order:
            u, i, _ = known[k]
            rating = ratings.get_real(u, i)
            sgd_step(users, items, u, i, rating, rate, penalty)
        t.resume()
        error = mean_squared_error(users, items, known)
        chart.add("mean squared error", epoch, error)
        if epoch > 1 and epoch % every != 0 and epoch != epochs:
            continue
        if epoch > 1:
            for u in range(users.rows()):  # the tables were not shown changing while recording was paused
                for f in range(users.cols()):
                    users.set_real(u, f, users.real_value(u, f))
            for i in range(items.rows()):
                for f in range(items.cols()):
                    items.set_real(i, f, items.real_value(i, f))
        t.set("epoch", epoch)
        t.set("mean squared error", error)
        fill_gaps(ratings, users, items, gaps)
        if epoch == 1 and epochs > 1:
            t.note(f"Skipping ahead: the tables are shown again every {every} epochs")
    return mean_squared_error(users, items, known)


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Predicted")
    names = input["users"]
    titles = input["items"]
    k = input["factors"]
    ratings = t.grid("ratings", {"values": input["ratings"], "row_labels": names, "col_labels": titles})
    factor_labels = [f"f{f + 1}" for f in range(k)]
    prng = Prng(input["seed"])
    # Small random starting vectors, users first, then items.
    start = [[0.1 + 0.4 * prng.next_double() for _ in range(k)] for _ in range(len(names) + len(titles))]
    users = t.grid("users", {"values": start[:len(names)], "row_labels": names, "col_labels": factor_labels})
    items = t.grid("items", {"values": start[len(names):], "row_labels": titles, "col_labels": factor_labels})
    chart = t.plot("training", ["mean squared error"], "epoch", "mean squared error")
    factorize(ratings, users, items, chart, t, prng, input["epochs"], input["every"], input["rate"], input["penalty"])
