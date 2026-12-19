"""False discovery control: a new version is compared with the old one on many metrics at once, and each
comparison gives a p-value. Testing every one at 0.05 finds differences that are not there; Bonferroni
divides the threshold by the number of tests and misses real ones; Benjamini-Hochberg sorts the
p-values and compares the k-th smallest with k times the Bonferroni threshold, which bounds the share
of false discoveries among what it declares. The pass and fail results are illustrative, made by a
stated rule from the shared Prng, and which metrics really changed is known only because of that."""

from algoviz import Prng, TracedGrid, TracedPlane, Tracer

NAMES = "ABCDEFGHIJKLMNOPQRST"
REAL, OLD_ONLY, NEW_ONLY, P_VALUE, RANK, PLAIN, BONFERRONI, HOCHBERG = 0, 1, 2, 3, 4, 5, 6, 7  # the rows of the table


def disagreements(tasks: int, skill: int, lift: int, luck: int, prng: Prng) -> tuple[int, int]:
    """Illustrative data, not measurements: run both versions on `tasks` tasks for one metric. A task has
    a difficulty from 0 to 99, and a version passes when its skill, moved up or down by as much as
    `luck`, is above it; the new version's skill is higher by `lift`. Return how many tasks only the
    old version passed and how many only the new one."""
    old_only = 0
    new_only = 0
    for _ in range(tasks):
        difficulty = prng.next_int(100)
        luck_old = prng.next_int(2 * luck + 1) - luck
        luck_new = prng.next_int(2 * luck + 1) - luck
        old = skill + luck_old > difficulty
        new = skill + lift + luck_new > difficulty
        if old and not new:
            old_only += 1
        elif new and not old:
            new_only += 1
    return old_only, new_only


def sign_test(old_only: int, new_only: int) -> float:
    """The exact two-sided sign test on the tasks where the versions disagree: if neither were better,
    each disagreement would go either way like a fair coin. The p-value is the chance that a fair coin
    splits them at least this unevenly."""
    n = old_only + new_only
    larger = max(old_only, new_only)
    term = 1.0
    for _ in range(n):
        term *= 0.5  # the chance of all n going one way
    tail = 0.0
    for j in range(n, larger - 1, -1):
        tail += term
        term = term * j / (n - j + 1)  # from "j go one way" to "j - 1 go one way"
    return min(2.0 * tail, 1.0)


def by_p_value(p: list[float]) -> list[int]:
    """The metrics in order of p-value, smallest first; of two equal ones the earlier metric first."""
    order: list[int] = []
    for i in range(len(p)):
        place = len(order)
        while place > 0 and p[order[place - 1]] > p[i]:
            place -= 1
        order.insert(place, i)
    return order


def within(p: float, k: int, m: int, alpha: float) -> bool:
    """Is p at most k times the Bonferroni threshold alpha / m? Written without the division."""
    return p * m <= k * alpha


def hochberg_cutoff(p: list[float], order: list[int], alpha: float, plane: TracedPlane, points: list[int]) -> int:
    """The Benjamini-Hochberg step-up: the largest rank k whose p-value is within k times the Bonferroni
    threshold. Every metric up to that rank is declared, including any that are above their own line.
    Returns 0 when no rank qualifies."""
    m = len(p)
    for k in range(m, 0, -1):
        plane.probe(points[order[k - 1]])
        if within(p[order[k - 1]], k, m, alpha):
            return k
    return 0


def declare(table: TracedGrid, row: int, declared: list[bool], real: list[int]) -> tuple[int, int, int]:
    """Show one method's verdicts. Return how many metrics it declared, how many of those did not
    really change, and how many real changes it missed."""
    found = 0
    false = 0
    missed = 0
    for i in range(len(declared)):
        if declared[i]:
            found += 1
            table.set_text(row, i, "yes")
            if real[i] == 1:
                table.mark(row, i, "done")
            else:
                false += 1
                table.mark(row, i, "target")
        elif real[i] == 1:
            missed += 1
            table.set_text(row, i, "miss")
            table.mark(row, i, "frontier")
    return found, false, missed


def summary(found: int, false: int, missed: int) -> str:
    return f"{found} declared, {false} false, {missed} missed"


def run(input: dict, t: Tracer) -> None:
    t.legend("path", "Really changed")
    t.legend("done", "Declared, and real")
    t.legend("target", "Declared, but nothing changed: a false discovery")
    t.legend("frontier", "A real change that was missed")
    t.legend("visited", "Uncorrected line")
    t.legend("tree", "Bonferroni line")
    t.legend("pivot", "Benjamini-Hochberg line")
    real = input["real"]
    given = input["given"]
    m = len(real)
    alpha = input["alpha"] / 100.0
    names = [NAMES[i] for i in range(m)]
    table = t.table("metrics", ["really changed", "only old passes", "only new passes", "p-value (%)", "rank",
                                "uncorrected", "Bonferroni", "Benjamini-Hochberg"], names)
    plane = t.plane("sorted p-values", input["plane"])
    top = plane.y_max()

    # One p-value per metric.
    prng = Prng(input["seed"])
    p: list[float] = []
    for i in range(m):
        if real[i] == 1:
            table.set_text(REAL, i, "yes")
            table.mark(REAL, i, "path")
        if len(given) > 0:
            p.append(given[i] / 10000.0)
        else:
            old_only, new_only = disagreements(input["tasks"], input["skill"], input["lift"] if real[i] == 1 else 0,
                                               input["luck"], prng)
            table.set(OLD_ONLY, i, old_only)
            table.set(NEW_ONLY, i, new_only)
            p.append(sign_test(old_only, new_only))
        percent = 100.0 * p[i]
        if percent < 0.01:
            table.set_text(P_VALUE, i, "<.01")
        elif percent < 10.0:
            table.set_real(P_VALUE, i, int(percent * 100.0 + 0.5) / 100.0)  # two decimal places
        else:
            table.set(P_VALUE, i, int(percent + 0.5))

    # Sort them, and draw each against its rank with the three lines it may be held to.
    order = by_p_value(p)
    plane.path("uncorrected line", [(0.0, 100.0 * alpha), (m + 1.0, 100.0 * alpha)], False, "visited")
    plane.path("Bonferroni line", [(0.0, 100.0 * alpha / m), (m + 1.0, 100.0 * alpha / m)], False, "tree")
    plane.path("Benjamini-Hochberg line", [(0.0, 0.0), (float(m), 100.0 * alpha)], False, "pivot")
    points = [0] * m
    above = 0
    for k in range(1, m + 1):
        i = order[k - 1]
        table.set(RANK, i, k)
        height = 100.0 * p[i]
        if height > top:
            height = top
            above += 1
        points[i] = plane.add(float(k), height, names[i])
        if real[i] == 1:
            plane.mark(points[i], "path")
    if above > 0:
        t.note(f"The {above} largest p-values are above the top of the chart and sit on its upper edge")

    plain = [within(p[i], m, m, alpha) for i in range(m)]
    found, false, missed = declare(table, PLAIN, plain, real)
    t.set("uncorrected", summary(found, false, missed))

    bonferroni = [within(p[i], 1, m, alpha) for i in range(m)]
    found, false, missed = declare(table, BONFERRONI, bonferroni, real)
    t.set("Bonferroni", summary(found, false, missed))

    cutoff = hochberg_cutoff(p, order, alpha, plane, points)
    t.set("Benjamini-Hochberg cutoff rank", cutoff)
    hochberg = [False] * m
    rescued = 0
    for k in range(1, cutoff + 1):
        hochberg[order[k - 1]] = True
        if not within(p[order[k - 1]], k, m, alpha):
            rescued += 1
    found, false, missed = declare(table, HOCHBERG, hochberg, real)
    t.set("Benjamini-Hochberg", summary(found, false, missed))
    if cutoff == 0:
        t.note("Walking down from the largest p-value, none is under the sloping line at its own rank: "
               "Benjamini-Hochberg declares nothing")
    elif rescued > 0:
        t.note(f"The p-value at rank {cutoff} is the largest one under the sloping line, so everything up to rank "
               f"{cutoff} is declared, including {rescued} above the line at {'its' if rescued == 1 else 'their'} "
               f"own rank")
    else:
        t.note(f"The p-value at rank {cutoff} is the largest one under the sloping line, so the {cutoff} smallest "
               f"are declared")
