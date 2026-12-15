"""Model routing by cascade: every request goes to a cheap model first, which answers and says how
confident it is. If the confidence is below a threshold the request escalates to a costly model, and its
answer is used instead. Sweeping the threshold trades cost against accuracy, and how good the trade is
depends on whether the cheap model's confidence can be trusted."""

from algoviz import Prng, TracedGrid, TracedPlot, Tracer

DIFFICULTY, CONFIDENCE, CHEAP_RIGHT, COSTLY_RIGHT = 0, 1, 2, 3  # the rows of the table of requests
ESCALATED, COST, CORRECT = 0, 1, 2  # the columns of the sweep


def stand_in_models(difficulties: list[int], overconfident: bool, costly_accuracy: int, prng: Prng,
                    requests: TracedGrid) -> None:
    """Stand-ins for the two models. The cheap one is right with probability (100 - difficulty) percent;
    its confidence is 100 - difficulty give or take 10 if it is trustworthy, or a high number that has
    nothing to do with the difficulty if it is overconfident. The costly one is right costly_accuracy
    percent of the time whatever the difficulty."""
    for r in range(len(difficulties)):
        difficulty = difficulties[r]
        cheap_right = prng.next_int(100) >= difficulty
        noise = prng.next_int(21)
        if overconfident:
            confidence = 75 + noise
        else:
            confidence = 100 - difficulty + noise - 10
        confidence = max(0, min(99, confidence))
        costly_right = prng.next_int(100) < costly_accuracy
        requests.set(DIFFICULTY, r, difficulty)
        requests.set(CONFIDENCE, r, confidence)
        requests.set(CHEAP_RIGHT, r, 1 if cheap_right else 0)
        requests.set(COSTLY_RIGHT, r, 1 if costly_right else 0)


def cascade(requests: TracedGrid, threshold: int, cheap_cost: int, costly_cost: int) -> tuple[int, int, int]:
    """Route every request at one threshold. Return how many escalated, the total cost and the number of
    correct answers."""
    escalated = 0
    cost = 0
    correct = 0
    for r in range(requests.cols()):
        cost += cheap_cost  # the cheap model always runs
        if requests.value(CONFIDENCE, r) < threshold:
            escalated += 1
            cost += costly_cost
            correct += requests.value(COSTLY_RIGHT, r)
            requests.mark(CONFIDENCE, r, "frontier")
        else:
            correct += requests.value(CHEAP_RIGHT, r)
    return escalated, cost, correct


def sweep(requests: TracedGrid, thresholds: list[int], cheap_cost: int, costly_cost: int, table: TracedGrid,
          chart: TracedPlot, t: Tracer) -> list[tuple[int, int, int]]:
    """Run the cascade at each threshold in turn, lowest first, and chart cost against accuracy."""
    results = []
    n = requests.cols()
    for threshold in thresholds:
        t.set("threshold", threshold)
        escalated, cost, correct = cascade(requests, threshold, cheap_cost, costly_cost)
        row = table.add_row(f"below {threshold}")
        table.set(row, ESCALATED, escalated)
        table.set(row, COST, cost)
        table.set(row, CORRECT, correct)
        chart.add("cascade", cost, correct / n)
        results.append((escalated, cost, correct))
    return results


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Escalated")
    t.legend("done", "Chosen threshold")
    difficulties = input["difficulties"]
    n = len(difficulties)
    requests = t.table("requests", ["difficulty", "confidence", "cheap right", "costly right"],
                       [str(r + 1) for r in range(n)])
    stand_in_models(difficulties, input["overconfident"], input["costly_accuracy"], Prng(input["seed"]), requests)
    table = t.table("sweep", [], ["escalated", "cost", "correct"])
    chart = t.plot("cost against accuracy", ["cascade", "straight line"], "total cost (cents)", "share correct")
    results = sweep(requests, input["thresholds"], input["cheap_cost"], input["costly_cost"], table, chart, t)
    # The straight line between the two ends is what escalating requests at random would give.
    first = results[0]
    last = results[-1]
    chart.add("straight line", first[1], first[2] / n)
    chart.add("straight line", last[1], last[2] / n)
    best = 0  # the cheapest threshold whose accuracy is within one answer of the best
    most = max(result[2] for result in results)
    while results[best][2] < most - 1:
        best += 1
    table.mark(best, CORRECT, "done")
    if best == len(results) - 1:
        t.note(f"Escalating everything costs {last[1]} cents for {last[2]} of {n} correct. No lower threshold "
               "comes within one answer of that: this confidence does not pick out the requests that need "
               "the costly model")
    else:
        t.note(f"Escalating everything costs {last[1]} cents for {last[2]} of {n} correct. Escalating only below "
               f"{input['thresholds'][best]} costs {results[best][1]} cents for {results[best][2]} correct")
