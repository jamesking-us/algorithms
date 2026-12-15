"""Parallelization, two ways. Voting: ask the same question several times and keep the most common
answer, which helps exactly when the right answer is more likely than any single wrong one. Sectioning:
split a job into independent parts, give each to its own worker, and join the results. The model is a
stand-in: a noisy answerer that is right with a fixed probability, drawn from the shared generator."""

from algoviz import Prng, TracedArray, TracedList, TracedPlot, Tracer


def noisy_answer(prng: Prng, truth: int, p: int, weights: list[int]) -> int:
    """The stand-in for one model call: the right answer `truth` p times in 100, otherwise one of the
    other answers, chosen in proportion to weights (one weight per wrong answer, in order)."""
    if prng.next_int(100) < p:
        return truth
    total = 0
    for weight in weights:
        total += weight
    pick = prng.next_int(total)
    k = 0
    while pick >= weights[k]:
        pick -= weights[k]
        k += 1
    return k if k < truth else k + 1  # the k-th answer that is not the right one


def plurality(answers: list[int], options: int) -> int:
    """The answer given most often. Among equals, the one that was given first."""
    count = [0] * options
    for answer in answers:
        count[answer] += 1
    best = 0
    for c in count:
        best = max(best, c)
    for answer in answers:
        if count[answer] == best:
            return answer
    return -1  # no answers at all


def vote(tally: TracedArray, samples: TracedList, t: Tracer, prng: Prng, n: int, truth: int, p: int,
         weights: list[int]) -> int:
    """Ask the question n times, tally the answers as they arrive, and return the winner."""
    tally.mark(truth, "target")
    answers: list[int] = []
    for _ in range(n):
        answer = noisy_answer(prng, truth, p, weights)
        answers.append(answer)
        samples.append(answer)
        tally.set(answer, tally.peek(answer) + 1)
    winner = plurality(answers, tally.size())
    tally.mark(winner, "done" if winner == truth else "rejected")
    return winner


def measure(prng: Prng, n: int, trials: int, options: int, truth: int, p: int, weights: list[int]) -> int:
    """How many of `trials` separate votes of n answers each come out right."""
    right = 0
    for _ in range(trials):
        answers = [noisy_answer(prng, truth, p, weights) for _ in range(n)]
        if plurality(answers, options) == truth:
            right += 1
    return right


def accuracy_chart(chart: TracedPlot, prng: Prng, sizes: list[int], trials: int, options: int, truth: int,
                   ps: list[int], weights: list[int]) -> list[list[int]]:
    """Measure the vote's accuracy for every p in `ps` and every number of votes in `sizes`, and chart
    it in percent. Return the counts of right outcomes, by p and then by size."""
    counts: list[list[int]] = []
    for p in ps:
        row: list[int] = []
        for n in sizes:
            right = measure(prng, n, trials, options, truth, p, weights)
            chart.add(f"p = {p}%", n, 100.0 * right / trials)
            row.append(right)
        counts.append(row)
    return counts


def section(job: TracedArray, results: TracedArray, t: Tracer) -> tuple[int, int]:
    """Sectioning: cut the job into as many runs of neighbouring items as there are result slots, let
    one worker total each run, and join the totals. A worker's time is the size of its part. Return
    the joined total and the time taken when the workers run side by side."""
    n = job.size()
    workers = results.size()
    longest = 0
    for w in range(workers):
        lo = w * n // workers
        hi = (w + 1) * n // workers - 1
        job.range("part", lo, hi)
        subtotal = 0
        for i in range(lo, hi + 1):
            subtotal += job.get(i)
        results.set(w, subtotal)
        longest = max(longest, subtotal)
    job.range("part", 0, -1)
    total = 0
    for w in range(workers):  # the join
        total += results.get(w)
    t.set("joined result", total)
    t.set("time in parallel", longest)
    return total, longest


def run(input: dict, t: Tracer) -> None:
    if "items" in input:
        job = t.array("job", input["items"])
        results = t.array("results", [0] * input["workers"])
        total, longest = section(job, results, t)
        t.note(f"One worker doing every part in turn would take {total} units of time; "
               f"{input['workers']} side by side take as long as the largest part, {longest}")
        return
    t.legend("target", "Right answer")
    t.legend("done", "Winner, right")
    t.legend("rejected", "Winner, wrong")
    prng = Prng(input["seed"])
    options, truth, ps, weights = input["options"], input["truth"], input["p"], input["weights"]
    tally = t.array("tally", [0] * options)
    samples = t.list("answers")
    winner = vote(tally, samples, t, prng, input["samples"], truth, ps[0], weights)
    t.note(f"Answer {truth} is the right one, and {tally.peek(truth)} of the {input['samples']} answers gave it: "
           f"the vote picks answer {winner}, which is {'right' if winner == truth else 'wrong'}")
    chart = t.plot("accuracy", [f"p = {p}%" for p in ps], "answers per vote", "votes that are right, %")
    t.note(f"Now measure: for each size of vote, {input['trials']} separate votes, for each chance p of a single right answer")
    accuracy_chart(chart, prng, input["sizes"], input["trials"], options, truth, ps, weights)
