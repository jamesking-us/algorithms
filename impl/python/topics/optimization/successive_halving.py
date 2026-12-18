"""Successive halving: give every configuration a small training budget, keep the best scoring part,
multiply the budget and repeat, so that most of the budget goes to the configurations that look best."""

from algoviz import Prng, Tracer, fmath

def learning_curve(final: float, speed: float, epochs: int) -> float:
    """The score a configuration would reach after some epochs of training, without measurement noise:
    it rises towards `final`, quickly at first, at a rate set by `speed`."""
    return final * (1.0 - fmath.exp(-speed * epochs))


def rounded(score: float) -> int:
    """A score as a whole number, for a bar; never below zero."""
    return int(score + 0.5) if score > 0.0 else 0


def ranked(alive: list[int], score: list[float]) -> list[int]:
    """The configurations in order of score, best first; equal scores keep their order. An insertion sort."""
    order = list(alive)
    for i in range(1, len(order)):
        moving = order[i]
        j = i
        while j > 0 and score[order[j - 1]] < score[moving]:
            order[j] = order[j - 1]
            j -= 1
        order[j] = moving
    return order


def successive_halving(finals: list[float], speeds: list[float], noise: float, keep_percent: int,
                       min_budget: int, growth: int, max_budget: int, prng: Prng,
                       t: Tracer) -> tuple[int, int, list[int]]:
    """Run the rungs until one configuration is left. Returns it, the epochs of training spent in all, and
    the epochs each configuration was given.

    Training resumes where it stopped, so a configuration that is kept only costs the epochs it has not
    had yet. At the full budget the best one left wins outright.
    """
    count = len(finals)
    bars = t.array("score", [0] * count)
    chart = t.plot("budget", ["successive halving", "train all fully"], "rung", "epochs spent")
    score = [0.0] * count
    trained = [0] * count  # the epochs each configuration has had
    alive = list(range(count))
    budget = min_budget if min_budget < max_budget else max_budget
    spent = 0
    rung = 0
    while True:
        rung += 1
        if len(alive) == 1:
            budget = max_budget  # the last one left is trained to the end
        t.set("rung", rung)
        t.set("epochs each", budget)
        for config in alive:
            spent += budget - trained[config]
            trained[config] = budget
            score[config] = learning_curve(finals[config], speeds[config], budget) + noise * prng.next_gaussian()
            bars.set(config, rounded(score[config]))
        t.set("epochs spent", spent)
        chart.add("successive halving", rung, spent)
        chart.add("train all fully", rung, count * max_budget)
        if len(alive) == 1:
            break
        keep = len(alive) * keep_percent // 100
        if keep < 1 or budget == max_budget:
            keep = 1
        t.note(f"Rung {rung} is scored. Trained: {len(alive)}, kept: {keep}, eliminated: {len(alive) - keep}")
        order = ranked(alive, score)
        kept = [False] * count
        for position in range(keep):
            kept[order[position]] = True
        for config in alive:
            if not kept[config]:
                bars.mark(config, "rejected")
        alive = [config for config in alive if kept[config]]
        if len(alive) == 1 and budget == max_budget:
            break
        budget = budget * growth if budget * growth < max_budget else max_budget
    bars.mark(alive[0], "done")
    return alive[0], spent, trained


def run(input: dict, t: Tracer) -> None:
    t.legend("rejected", "Eliminated")
    t.legend("done", "Winner")
    t.legend("target", "Best at the full budget")
    finals = [float(config[0]) for config in input["configurations"]]
    speeds = [float(config[1]) for config in input["configurations"]]
    max_budget = input["max_budget"]
    winner, spent, trained = successive_halving(finals, speeds, input["noise"], input["keep_percent"],
                                                input["min_budget"], input["growth"], max_budget,
                                                Prng(input["seed"]), t)

    # What nobody running the search gets to see: every configuration trained to the end, without noise.
    truth = [learning_curve(finals[config], speeds[config], max_budget) for config in range(len(finals))]
    best = 0
    for config in range(1, len(truth)):
        if truth[config] > truth[best]:
            best = config
    reveal = t.array("score at the full budget", [rounded(value) for value in truth])
    reveal.mark(best, "target")
    reveal.mark(winner, "done")
    full = len(finals) * max_budget
    if winner == best:
        t.note(f"Configuration {winner} won and is also the best at the full budget. "
               f"The search spent {spent} epochs; training all {len(finals)} fully takes {full}")
    else:
        t.note(f"Configuration {winner} won with {rounded(truth[winner])} at the full budget, but configuration "
               f"{best} would have reached {rounded(truth[best])}: it was eliminated after {trained[best]} of "
               f"{max_budget} epochs. "
               f"The search spent {spent} epochs; training all {len(finals)} fully takes {full}")
