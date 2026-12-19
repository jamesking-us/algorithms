"""Sequential testing: compare two systems one task at a time with Wald's sequential probability ratio
test. Only the tasks on which the two disagree carry evidence. Each one moves the log likelihood ratio
between "B is no better" (B wins half the disagreements) and "B is better by the stated margin" up or
down by a fixed step, and the test stops as soon as the ratio crosses a boundary set by the two error
rates. The second mode shows the mistake this replaces: running an ordinary fixed-size test after every
task and stopping the first time it says "significant". The outcomes are illustrative, made by a stated
rule from the shared Prng."""

from algoviz import Prng, TracedGrid, TracedPlot, Tracer, fmath

BOTH_PASS, ONLY_A, ONLY_B, BOTH_FAIL = 0, 1, 2, 3  # the rows of the outcomes table
BETTER, NO_BETTER, UNDECIDED = 1, -1, 0  # how a test ends
PEEKING, ONCE, SEQUENTIAL = 0, 1, 2  # the rows of the table of experiments
FIXED_CAP = 600  # the largest fixed-size test searched for


def run_task(skill_a: int, skill_b: int, luck: int, prng: Prng) -> tuple[int, int]:
    """Illustrative data, not measurements: the task has a difficulty from 0 to 99, and a system passes
    it when its skill, moved up or down by as much as `luck`, is above the difficulty."""
    difficulty = prng.next_int(100)
    luck_a = prng.next_int(2 * luck + 1) - luck
    luck_b = prng.next_int(2 * luck + 1) - luck
    return (1 if skill_a + luck_a > difficulty else 0), (1 if skill_b + luck_b > difficulty else 0)


def upper_tail(n: int, k: int, p: float) -> float:
    """The chance of k or more successes in n tries that each succeed with chance p: the sum of the
    binomial terms from n down to k, each made from the one above it."""
    term = 1.0
    for _ in range(n):
        term *= p  # p^n, the chance that every try succeeds
    total = 0.0
    for j in range(n, k - 1, -1):
        total += term
        term = term * j / (n - j + 1) * (1.0 - p) / p
    return total


def fixed_size(p1: float, alpha: float, beta: float) -> int:
    """The smallest number of disagreements at which a test planned in advance has the same two error
    rates: it calls B better when B wins at least c of n, with c the smallest count that chance alone
    reaches with probability at most alpha, and it must then catch a real margin with probability at
    least 1 - beta. Returns 0 if none up to FIXED_CAP does."""
    for n in range(1, FIXED_CAP + 1):
        # Walk c down from n while the chance of c or more wins by luck stays within alpha.
        null_term = 1.0
        real_term = 1.0
        for _ in range(n):
            null_term *= 0.5
            real_term *= p1
        null_tail = 0.0
        power = 0.0
        c = n
        while c >= 0 and null_tail + null_term <= alpha:
            null_tail += null_term
            power += real_term
            null_term = null_term * c / (n - c + 1)
            real_term = real_term * c / (n - c + 1) * (1.0 - p1) / p1
            c -= 1
        if power >= 1.0 - beta:
            return n
    return 0


class Sprt:
    """Wald's test between "B wins half the disagreements" and "B wins p1 of them"."""

    def __init__(self, p1: float, alpha: float, beta: float) -> None:
        self.win = fmath.log(p1 / 0.5)  # what a disagreement B wins adds to the ratio
        self.loss = fmath.log((1.0 - p1) / 0.5)  # what one A wins adds: a negative number
        self.accept = fmath.log((1.0 - beta) / alpha)  # at or above this: B is better
        self.reject = fmath.log(beta / (1.0 - alpha))  # at or below this: B is no better
        self.ratio = 0.0

    def update(self, a: int, b: int) -> int:
        """Take in one task and say whether the test has ended."""
        if b > a:
            self.ratio += self.win
        elif a > b:
            self.ratio += self.loss
        if self.ratio >= self.accept:
            return BETTER
        if self.ratio <= self.reject:
            return NO_BETTER
        return UNDECIDED


def thousandths(value: float) -> str:
    """A probability to three decimal places, written the same way in every language."""
    shown = int(value * 1000.0 + 0.5)
    digits = str(shown % 1000)
    while len(digits) < 3:
        digits = "0" + digits
    return str(shown // 1000) + "." + digits


def sequential_test(sprt: Sprt, limit: int, skill_a: int, skill_b: int, luck: int, prng: Prng, outcomes: TracedGrid,
                    chart: TracedPlot) -> tuple[int, int, int, int]:
    """Run tasks until the ratio crosses a boundary or the limit is reached. Return the verdict, the
    tasks used, and how many disagreements went to A and to B."""
    counts = [0, 0, 0, 0]
    verdict = UNDECIDED
    tasks = 0
    while tasks < limit and verdict == UNDECIDED:
        a, b = run_task(skill_a, skill_b, luck, prng)
        tasks += 1
        row = 2 * (1 - a) + (1 - b)
        counts[row] += 1
        outcomes.set(row, 0, counts[row])
        verdict = sprt.update(a, b)
        chart.add("evidence", tasks, sprt.ratio)
    return verdict, tasks, counts[ONLY_A], counts[ONLY_B]


def show_sequential(input: dict, t: Tracer) -> None:
    t.legend("active", "A disagreement: counts as evidence")
    alpha = input["alpha"] / 100.0
    beta = input["beta"] / 100.0
    p1 = input["margin"] / 100.0
    limit = input["limit"]
    sprt = Sprt(p1, alpha, beta)
    outcomes = t.table("outcomes", ["both pass", "only A", "only B", "both fail"], ["tasks"])
    outcomes.mark(ONLY_A, 0, "active")
    outcomes.mark(ONLY_B, 0, "active")
    chart = t.plot("log likelihood ratio", ["evidence", "B is better", "B is no better"], "task", "log likelihood ratio")
    chart.add("B is better", 0, sprt.accept)
    chart.add("B is better", limit, sprt.accept)
    chart.add("B is no better", 0, sprt.reject)
    chart.add("B is no better", limit, sprt.reject)
    chart.add("evidence", 0, 0.0)
    planned = fixed_size(p1, alpha, beta)
    t.set("a fixed-size test needs (disagreements)", planned if planned > 0 else f"more than {FIXED_CAP}")
    t.note("Each task only B passes moves the evidence up, each task only A passes moves it down further, and "
           "a task both pass or both fail leaves it where it is. The test stops at the first line it reaches")
    verdict, tasks, wins_a, wins_b = sequential_test(sprt, limit, input["skill_a"], input["skill_b"], input["luck"],
                                                     Prng(input["seed"]), outcomes, chart)
    t.set("tasks used", tasks)
    t.set("disagreements used", wins_a + wins_b)
    split = f"{wins_b} of the {wins_a + wins_b} disagreements went to B"
    if verdict == BETTER:
        t.set("verdict", "B is better")
        t.note(f"After {tasks} tasks {split} and the evidence crosses the upper line: stop and call B better")
    elif verdict == NO_BETTER:
        t.set("verdict", "B is no better")
        t.note(f"After {tasks} tasks {split} and the evidence crosses the lower line: stop and call B no better")
    else:
        t.set("verdict", "undecided")
        t.note(f"The limit of {limit} tasks is reached with the evidence still between the lines: {split}, too "
               f"close to either claim to settle it")


def one_experiment(limit: int, skill_a: int, skill_b: int, luck: int, p1: float, alpha: float, beta: float, prng: Prng,
                   chart: TracedPlot | None) -> tuple[int, bool, bool, float]:
    """One experiment of `limit` tasks, read three ways. Return the task at which a peeker stops (0 if
    never), whether one test at the end calls B better, whether the sequential test does, and the
    p-value at the end. With a chart, the p-value is drawn after every disagreement."""
    sprt = Sprt(p1, alpha, beta)
    sequential = UNDECIDED
    wins_a = 0
    wins_b = 0
    stopped_at = 0
    p_value = 1.0
    for task in range(1, limit + 1):
        a, b = run_task(skill_a, skill_b, luck, prng)
        if sequential == UNDECIDED:
            sequential = sprt.update(a, b)
        if a == b:
            continue
        if b > a:
            wins_b += 1
        else:
            wins_a += 1
        # The ordinary test: how often would chance alone give B this many of the disagreements?
        p_value = upper_tail(wins_a + wins_b, wins_b, 0.5)
        if chart is not None:
            chart.add("p-value", task, p_value)
        if stopped_at == 0 and p_value < alpha:
            stopped_at = task
    return stopped_at, p_value < alpha, sequential == BETTER, p_value


def show_peeking(input: dict, t: Tracer) -> None:
    alpha = input["alpha"] / 100.0
    beta = input["beta"] / 100.0
    p1 = input["margin"] / 100.0
    limit = input["limit"]
    experiments = input["experiments"]
    skill_a = input["skill_a"]
    skill_b = input["skill_b"]
    luck = input["luck"]
    prng = Prng(input["seed"])
    first = t.plot("p-value in experiment 1", ["p-value", "threshold"], "task", "p-value")
    first.add("threshold", 0, alpha)
    first.add("threshold", limit, alpha)
    declared = t.table("experiments that call B better", ["peek after every task", "one test at the end",
                                                          "sequential test"], ["count", "percent"])
    rate = t.plot("called better (percent of experiments)", ["peeking", "one test", "sequential"], "experiments",
                  "percent")
    counts = [0, 0, 0]
    shown = [-1, -1, -1]
    batch = max(experiments // 15, 1)
    for e in range(1, experiments + 1):
        stopped_at, once, sequential, p_value = one_experiment(limit, skill_a, skill_b, luck, p1, alpha, beta, prng,
                                                              first if e == 1 else None)
        if e == 1 and stopped_at > 0:
            t.note(f"Experiment 1: after task {stopped_at} the p-value is below {thousandths(alpha)}. Someone who "
                   f"checks after every task stops here and reports that B is better. Left to run, the same "
                   f"experiment ends with p = {thousandths(p_value)}")
        elif e == 1:
            t.note(f"Experiment 1: the p-value never drops below {thousandths(alpha)}, so checking after every "
                   f"task changes nothing this time. It ends with p = {thousandths(p_value)}")
        if stopped_at > 0:
            counts[PEEKING] += 1
        if once:
            counts[ONCE] += 1
        if sequential:
            counts[SEQUENTIAL] += 1
        if e == 1 or e % batch == 0 or e == experiments:
            t.set("experiments", e)
            for row in range(3):
                if counts[row] != shown[row]:
                    declared.set(row, 0, counts[row])
                    shown[row] = counts[row]
            rate.add("peeking", e, 100.0 * counts[PEEKING] / e)
            rate.add("one test", e, 100.0 * counts[ONCE] / e)
            rate.add("sequential", e, 100.0 * counts[SEQUENTIAL] / e)
    for row in range(3):
        declared.set(row, 1, (200 * counts[row] + experiments) // (2 * experiments))
    same = skill_a == skill_b
    t.note(f"Of {experiments} experiments, checking after every task calls B better in {counts[PEEKING]}, one test "
           f"at the end in {counts[ONCE]} and the sequential test in {counts[SEQUENTIAL]}. "
           + ("The two systems are the same, so every one of those is a false alarm"
              if same else "The two systems really differ here, so these are not all false alarms"))


def run(input: dict, t: Tracer) -> None:
    if input["mode"] == "peeking":
        show_peeking(input, t)
    else:
        show_sequential(input, t)
