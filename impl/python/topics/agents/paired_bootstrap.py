"""Paired bootstrap: two systems were scored pass or fail on the same eval tasks, and one passed more.
To see how far that difference could be an accident of which tasks were in the set, draw a new set of
the same size from the tasks, with replacement, many times, and recompute the difference each time. The
spread of those differences gives a confidence interval, and the share of resamples in which the first
system is ahead says how sure the ranking is. The unpaired version draws the tasks separately for each
system, which throws away the fact that both met the same tasks. The outcomes are illustrative, made by
a stated rule from the shared Prng."""

from algoviz import Prng, TracedArray, TracedGrid, Tracer

BINS = 17  # bars of the histogram
TASKS, DRAWN = 0, 1  # the columns of the outcomes table
DETAILED = 4  # resamples shown one at a time


def make_outcomes(tasks: int, skill_a: int, skill_b: int, luck: int, prng: Prng) -> tuple[list[int], list[int]]:
    """Illustrative data, not measurements: every task has a difficulty from 0 to 99, and a system
    passes it when its skill, moved up or down by as much as `luck`, is above the difficulty. Both
    systems meet the same difficulty, which is what makes their outcomes go together."""
    a = []
    b = []
    for _ in range(tasks):
        difficulty = prng.next_int(100)
        luck_a = prng.next_int(2 * luck + 1) - luck
        luck_b = prng.next_int(2 * luck + 1) - luck
        a.append(1 if skill_a + luck_a > difficulty else 0)
        b.append(1 if skill_b + luck_b > difficulty else 0)
    return a, b


def count_outcomes(a: list[int], b: list[int], paired: bool) -> list[int]:
    """The four numbers the table shows. Paired, the tasks sorted by what the two systems did: both
    passed, only A, only B, both failed. Unpaired, each system on its own: A passed, A failed, B
    passed, B failed."""
    counts = [0, 0, 0, 0]
    for i in range(len(a)):
        if paired:
            counts[2 * (1 - a[i]) + (1 - b[i])] += 1
        else:
            counts[1 - a[i]] += 1
            counts[3 - b[i]] += 1
    return counts


def resample(a: list[int], b: list[int], paired: bool, prng: Prng) -> list[int]:
    """Draw as many tasks as there are, with replacement, and count the outcomes among the draws, in
    the order of `count_outcomes`. Paired, both systems are scored on the same draws; unpaired, each
    gets draws of its own."""
    n = len(a)
    drawn = [0, 0, 0, 0]
    for _ in range(n):
        i = prng.next_int(n)
        if paired:
            drawn[2 * (1 - a[i]) + (1 - b[i])] += 1
        else:
            j = prng.next_int(n)
            drawn[1 - a[i]] += 1
            drawn[3 - b[j]] += 1
    return drawn


def difference(counts: list[int], paired: bool) -> int:
    """A's passes minus B's. Tasks both passed or both failed cancel, so paired it is "only A" minus
    "only B"."""
    return counts[1] - counts[2] if paired else counts[0] - counts[2]


def bin_of(value: int, low: int, width: int) -> int:
    """The bar a difference falls in: bar 0 starts at `low` and every bar is `width` tasks wide.
    Differences beyond the ends go in the end bars."""
    if value < low:
        return 0
    return min((value - low) // width, BINS - 1)


def bootstrap(a: list[int], b: list[int], paired: bool, resamples: int, low: int, width: int, prng: Prng,
              bars: TracedArray, outcomes: TracedGrid, t: Tracer) -> tuple[int, int, int, int]:
    """Resample `resamples` times. Return the bounds of the middle 95% of the differences, in how many
    resamples A was ahead, and in how many the two were level."""
    n = len(a)
    tally = [0] * (2 * n + 1)  # tally[d + n] counts the resamples with difference d
    heights = [0] * BINS
    batch = max(resamples // 10, 1)
    for r in range(resamples):
        drawn = resample(a, b, paired, prng)
        d = difference(drawn, paired)
        tally[d + n] += 1
        heights[bin_of(d, low, width)] += 1
        if r < DETAILED:  # the first few, in full
            for row in range(4):
                outcomes.set(row, DRAWN, drawn[row])
            t.set("difference in this resample", d)
        if r < DETAILED or (r + 1) % batch == 0 or r + 1 == resamples:
            t.set("resamples", r + 1)
            for k in range(BINS):
                if heights[k] != bars.peek(k):
                    bars.set(k, heights[k])
    # The middle 95%: step over the lowest and the highest 2.5% of the sorted differences.
    skip = resamples * 25 // 1000
    lower = -n
    below = tally[0]
    while below <= skip:
        lower += 1
        below += tally[lower + n]
    upper = n
    above = tally[2 * n]
    while above <= skip:
        upper -= 1
        above += tally[upper + n]
    ahead = 0
    for d in range(1, n + 1):
        ahead += tally[d + n]
    return lower, upper, ahead, tally[n]


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Counts towards the difference")
    t.legend("pivot", "No difference")
    n = input["tasks"]
    paired = input["paired"]
    resamples = input["resamples"]
    low = input["low"]
    width = input["bin"]
    prng = Prng(input["seed"])
    a, b = make_outcomes(n, input["skill_a"], input["skill_b"], input["luck"], prng)
    rows = ["both pass", "only A", "only B", "both fail"] if paired else ["A passes", "A fails", "B passes", "B fails"]
    outcomes = t.table("outcomes", rows, ["tasks", "drawn"])
    counts = count_outcomes(a, b, paired)
    for row in range(4):
        outcomes.set(row, TASKS, counts[row])
    outcomes.mark(1 if paired else 0, TASKS, "active")
    outcomes.mark(2, TASKS, "active")
    observed = difference(counts, paired)
    t.set("observed difference", observed)
    bars = t.array("differences", [0] * BINS)
    bars.mark(bin_of(0, low, width), "pivot")
    t.note(f"Each bar counts the resamples whose difference falls in a range {width} "
           f"{'task' if width == 1 else 'tasks'} wide. Bar 0 starts at {low}, and the marked bar holds a "
           "difference of zero")
    lower, upper, ahead, level = bootstrap(a, b, paired, resamples, low, width, prng, bars, outcomes, t)
    bars.range("95%", bin_of(lower, low, width), bin_of(upper, low, width))
    t.set("interval", f"{lower} to {upper}")
    t.set("A ahead", ahead)
    passes_a = counts[0] + counts[1] if paired else counts[0]
    passes_b = counts[0] + counts[2] if paired else counts[2]
    verdict = ("the interval includes 0, so this eval cannot tell the two apart" if lower <= 0 <= upper
               else "the interval excludes 0, so the difference is unlikely to be an accident of the task set")
    t.note(f"A passes {passes_a} of {n} tasks and B {passes_b}: {observed} apart. In {ahead} of {resamples} "
           f"{'paired' if paired else 'unpaired'} resamples A is ahead ({level} level), and 95% of the differences lie "
           f"from {lower} to {upper} tasks: {verdict}")
