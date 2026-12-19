"""Evaluating and running agents (sequential testing, false discovery control, item response theory,
a contamination check, reflexion, hedged requests, a semantic cache and workspace snapshots), each
checked against an independent model written with exact fractions, brute force or the standard library,
or against the properties that define it."""

import io
import json
import math
from collections import Counter
from fractions import Fraction
from pathlib import Path

from hypothesis import assume, given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p9_evals import (corpus_and_benchmark, many_metrics, pass_fail_matrix, questions_over_time,
                              requests_to_a_service, scripted_steps, systems_task_by_task, task_with_pitfalls)
from topics.agents import (contamination_check, false_discovery_control, hedged_requests, item_response_theory,
                           reflexion, sequential_testing, workspace_snapshots)
from topics.language_models import semantic_cache

CATALOG = Path(__file__).resolve().parents[3] / "catalog"


def traced(module, input: dict) -> list[dict]:
    out = io.StringIO()
    module.run(input, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def last_var(trace: list[dict], name: str):
    values = [event["value"] for event in trace if event["op"] == "var" and event["name"] == name]
    return values[-1] if values else None


def cells(trace: list[dict], id: str) -> dict[tuple[int, int], object]:
    """What every cell of a table shows at the end of the trace."""
    shown: dict[tuple[int, int], object] = {}
    for event in trace:
        if event.get("id") != id:
            continue
        if event["op"] == "grid.new" and event["values"] is not None:
            for r, row in enumerate(event["values"]):
                for c, value in enumerate(row):
                    if value is not None:
                        shown[(r, c)] = value
        elif event["op"] == "grid.set":
            shown[(event["r"], event["c"])] = event["value"]
        elif event["op"] == "grid.text":
            shown[(event["r"], event["c"])] = event["text"]
    return shown


def marks(trace: list[dict], id: str) -> dict[tuple[int, int], str]:
    return {(event["r"], event["c"]): event["state"] for event in trace
            if event.get("id") == id and event["op"] == "grid.mark"}


seeds = st.integers(0, 2**32 - 1)


def exact_tail(n: int, k: int, p: Fraction) -> Fraction:
    """The chance of k or more successes in n tries, as an exact fraction."""
    return sum((math.comb(n, j) * p**j * (1 - p) ** (n - j) for j in range(max(k, 0), n + 1)), Fraction(0))


# -- sequential testing ------------------------------------------------------------------


@given(st.integers(0, 60), st.integers(0, 61), st.integers(5, 95))
def test_upper_tail_is_the_binomial_tail(n, k, percent):
    k = min(k, n + 1)
    exact = exact_tail(n, k, Fraction(percent, 100))
    assert math.isclose(sequential_testing.upper_tail(n, k, percent / 100.0), float(exact), rel_tol=1e-9, abs_tol=1e-15)


def test_fixed_size_is_the_smallest_test_with_both_error_rates():
    # Every combination, not a sample: the search compares sums with the two rates, and a draw that
    # landed within rounding of one would make a sampled test flaky. Whole numbers throughout.
    for margin in (70, 75, 80, 90):
        for alpha in (1, 5, 10):
            for beta in (10, 20):
                found = 0
                for n in range(1, 120):
                    # The smallest count that chance alone reaches with probability at most alpha.
                    c, above = n + 1, 0
                    while c > 0 and 100 * (above + math.comb(n, c - 1)) <= alpha * 2**n:
                        c -= 1
                        above += math.comb(n, c)
                    power = sum(math.comb(n, j) * margin**j * (100 - margin) ** (n - j) for j in range(c, n + 1))
                    if 100 * power >= (100 - beta) * 100**n:
                        found = n
                        break
                assert found > 0
                assert sequential_testing.fixed_size(margin / 100.0, alpha / 100.0, beta / 100.0) == found


def replay_tasks(s: dict, count: int, prng: Prng) -> list[tuple[int, int]]:
    """The outcomes the stated rule gives, drawn here from scratch."""
    tasks = []
    for _ in range(count):
        difficulty = prng.next_int(100)
        luck_a = prng.next_int(2 * s["luck"] + 1) - s["luck"]
        luck_b = prng.next_int(2 * s["luck"] + 1) - s["luck"]
        tasks.append((int(s["skill_a"] + luck_a > difficulty), int(s["skill_b"] + luck_b > difficulty)))
    return tasks


def closed_form_sprt(tasks: list[tuple[int, int]], p1: float, alpha: float, beta: float) -> tuple[int, int, bool]:
    """Where Wald's test stops, from the counts of disagreements: the verdict (1, -1, or 0 for
    undecided), the tasks used, and whether any ratio came within rounding of a boundary."""
    accept, reject = math.log((1 - beta) / alpha), math.log(beta / (1 - alpha))
    wins = losses = 0
    close = False
    for used, (a, b) in enumerate(tasks, start=1):
        wins += b > a
        losses += a > b
        ratio = wins * math.log(p1 / 0.5) + losses * math.log((1 - p1) / 0.5)
        close = close or min(abs(ratio - accept), abs(ratio - reject)) < 1e-9
        if ratio >= accept:
            return 1, used, close
        if ratio <= reject:
            return -1, used, close
    return 0, len(tasks), close


@given(seeds)
@settings(deadline=None)
def test_sequential_test_stops_where_the_counts_say(seed):
    s = systems_task_by_task(Prng(seed))
    s["mode"] = "sequential"
    p1, alpha, beta = s["margin"] / 100.0, s["alpha"] / 100.0, s["beta"] / 100.0
    tasks = replay_tasks(s, s["limit"], Prng(s["seed"]))
    verdict, used, close = closed_form_sprt(tasks, p1, alpha, beta)
    assume(not close)  # a ratio within rounding of a boundary may fall either side of it
    trace = traced(sequential_testing, s)
    assert last_var(trace, "tasks used") == used
    assert last_var(trace, "verdict") == {1: "B is better", -1: "B is no better", 0: "undecided"}[verdict]
    counts = Counter(tasks[:used])
    shown = cells(trace, "outcomes")
    assert [shown.get((row, 0), 0) for row in range(4)] == [counts[(1, 1)], counts[(1, 0)], counts[(0, 1)], counts[(0, 0)]]
    assert last_var(trace, "disagreements used") == counts[(1, 0)] + counts[(0, 1)]
    evidence = [e["y"] for e in trace if e["op"] == "plot.add" and e["series"] == "evidence"]
    assert len(evidence) == used + 1
    # The evidence moves only on a disagreement, up for B and down for A.
    for (a, b), before, after in zip(tasks, evidence, evidence[1:]):
        assert (after > before) == (b > a) and (after < before) == (a > b)


@given(seeds)
@settings(deadline=None)
def test_peeking_stops_at_the_first_small_p_value(seed):
    s = systems_task_by_task(Prng(seed))
    alpha = Fraction(s["alpha"], 100)
    prng = Prng(s["seed"])
    tasks = replay_tasks(s, s["limit"], Prng(s["seed"]))
    wins = losses = 0
    stopped_at = 0
    p_value = Fraction(1)
    for task, (a, b) in enumerate(tasks, start=1):
        if a == b:
            continue
        wins += b > a
        losses += a > b
        p_value = exact_tail(wins + losses, wins, Fraction(1, 2))
        assume(abs(p_value - alpha) > Fraction(1, 10**12))  # too close to the threshold for floats to call
        if stopped_at == 0 and p_value < alpha:
            stopped_at = task
    verdict, _, close = closed_form_sprt(tasks, s["margin"] / 100.0, s["alpha"] / 100.0, s["beta"] / 100.0)
    assume(not close)
    result = sequential_testing.one_experiment(s["limit"], s["skill_a"], s["skill_b"], s["luck"], s["margin"] / 100.0,
                                               s["alpha"] / 100.0, s["beta"] / 100.0, prng, None)
    assert result[:3] == (stopped_at, p_value < alpha, verdict == 1)
    assert math.isclose(result[3], float(p_value), rel_tol=1e-9)
    # Whoever stops at the first small p-value calls every experiment that one test at the end calls.
    assert stopped_at > 0 or not result[1]


def test_peeking_inflates_false_alarms_and_the_sequential_test_does_not():
    # Fixed seeds: 1500 experiments on two equal systems, read three ways.
    alpha, beta = 0.05, 0.2
    prng = Prng(11)
    peeking = once = sequential = 0
    for _ in range(1500):
        stopped_at, at_end, by_sprt, _ = sequential_testing.one_experiment(150, 50, 50, 40, 0.75, alpha, beta, prng, None)
        peeking += stopped_at > 0
        once += at_end
        sequential += by_sprt
    assert once <= 1500 * alpha  # the exact test is conservative
    assert sequential <= 1500 * alpha / (1 - beta)  # Wald's bound on the false alarm rate
    assert peeking > 2 * 1500 * alpha


# -- false discovery control -------------------------------------------------------------


@given(st.integers(0, 80), st.integers(0, 80))
def test_sign_test_is_the_exact_two_sided_binomial_test(old_only, new_only):
    n = old_only + new_only
    exact = min(2 * exact_tail(n, max(old_only, new_only), Fraction(1, 2)), Fraction(1))
    assert math.isclose(false_discovery_control.sign_test(old_only, new_only), float(exact), rel_tol=1e-9)
    assert false_discovery_control.sign_test(old_only, new_only) == false_discovery_control.sign_test(new_only, old_only)


@given(st.lists(st.integers(0, 10000), min_size=1, max_size=20), st.sampled_from([1, 5, 10, 25]))
def test_three_corrections_against_their_definitions(units, alpha_percent):
    m = len(units)
    p = [u / 10000.0 for u in units]
    alpha = alpha_percent / 100.0
    # In whole numbers, "p <= k * alpha / m" is u * m * 100 <= k * alpha_percent * 10000. Leave out the
    # draws where some p-value sits exactly on a line: there the floating-point comparison may go either way.
    assume(all(u * m * 100 != k * alpha_percent * 10000 for u in units for k in range(1, m + 1)))

    def under(u: int, k: int) -> bool:
        return u * m * 100 <= k * alpha_percent * 10000

    order = false_discovery_control.by_p_value(p)
    assert order == sorted(range(m), key=lambda i: (units[i], i))
    for i in range(m):
        assert false_discovery_control.within(p[i], m, m, alpha) == (Fraction(units[i], 10000) <= Fraction(alpha_percent, 100))
        assert false_discovery_control.within(p[i], 1, m, alpha) == under(units[i], 1)
    # Benjamini-Hochberg by its adjusted p-values: a metric is declared when the smallest value of
    # p(k) * m / k over its own rank and every later one is at most alpha.
    ranked = sorted(units)
    adjusted = [min(Fraction(ranked[k - 1] * m, 10000 * k) for k in range(rank, m + 1)) for rank in range(1, m + 1)]
    expected = sum(1 for q in adjusted if q <= Fraction(alpha_percent, 100))
    plane = Tracer.none().plane("p", {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1})
    cutoff = false_discovery_control.hochberg_cutoff(p, order, alpha, plane, [0] * m)
    assert cutoff == expected


@given(seeds)
@settings(deadline=None)
def test_corrections_are_nested_and_the_counts_add_up(seed):
    f = many_metrics(Prng(seed))
    trace = traced(false_discovery_control, f)
    m = len(f["real"])
    shown = cells(trace, "metrics")
    declared = {row: {c for c in range(m) if shown.get((row, c)) == "yes"} for row in (5, 6, 7)}
    # Bonferroni declares a subset of what Benjamini-Hochberg does, and that a subset of the uncorrected.
    assert declared[6] <= declared[7] <= declared[5]
    real = {c for c in range(m) if f["real"][c] == 1}
    for row, name in ((5, "uncorrected"), (6, "Bonferroni"), (7, "Benjamini-Hochberg")):
        missed = {c for c in range(m) if shown.get((row, c)) == "miss"}
        assert missed == real - declared[row]
        assert last_var(trace, name) == (f"{len(declared[row])} declared, {len(declared[row] - real)} false, "
                                         f"{len(missed)} missed")
    # Benjamini-Hochberg declares exactly the metrics up to its cutoff rank.
    ranks = {c: shown[(4, c)] for c in range(m)}
    assert sorted(ranks.values()) == list(range(1, m + 1))
    assert declared[7] == {c for c in range(m) if ranks[c] <= last_var(trace, "Benjamini-Hochberg cutoff rank")}
    if not f["given"]:
        prng = Prng(f["seed"])
        for c in range(m):
            old = new = 0
            lift = f["lift"] if f["real"][c] == 1 else 0
            for _ in range(f["tasks"]):
                difficulty = prng.next_int(100)
                passed_old = f["skill"] + prng.next_int(2 * f["luck"] + 1) - f["luck"] > difficulty
                passed_new = f["skill"] + lift + prng.next_int(2 * f["luck"] + 1) - f["luck"] > difficulty
                old += passed_old and not passed_new
                new += passed_new and not passed_old
            assert (shown.get((1, c), 0), shown.get((2, c), 0)) == (old, new)


def test_uncorrected_testing_finds_false_positives_and_the_corrections_fewer():
    # Twenty metrics with nothing changed, forty times over, with fixed seeds.
    plain = bonferroni = hochberg = 0
    for seed in range(40):
        trace = traced(false_discovery_control, {
            "alpha": 5, "tasks": 100, "skill": 50, "lift": 0, "luck": 30, "seed": seed, "real": [0] * 20, "given": [],
            "plane": {"x_min": 0, "x_max": 21, "y_min": 0, "y_max": 12}})
        plain += int(last_var(trace, "uncorrected").split(" ")[0])
        bonferroni += int(last_var(trace, "Bonferroni").split(" ")[0])
        hochberg += int(last_var(trace, "Benjamini-Hochberg").split(" ")[0])
    assert plain >= 10 and bonferroni <= 3 and hochberg <= 3 and plain <= 40 * 20 * 0.05 + 15


# -- item response theory ----------------------------------------------------------------


def reference_likelihood(results, ability, difficulty) -> float:
    total = 0.0
    for s, row in enumerate(results):
        for k, x in enumerate(row):
            if x != item_response_theory.NOT_RUN:
                p = 1.0 / (1.0 + math.exp(difficulty[k] - ability[s]))
                total += math.log(p if x == 1 else 1.0 - p)
    return total


def small_matrix(seed: int) -> list[list[int]]:
    """At most 8 systems and 12 tasks: the sizes for which the fixed step is provably short enough."""
    return item_response_theory.read_matrix(pass_fail_matrix(Prng(seed))["matrix"])


@given(seeds)
@settings(deadline=None, max_examples=40)
def test_every_step_of_the_fit_raises_the_likelihood(seed):
    # Gradient ascent with a fixed step never lowers a concave function whose slope changes by at most
    # 1/step per unit, and clamping to a box keeps that true. Here the slope changes by at most
    # (systems + tasks) / 4 per unit, which is 5 for the largest matrix, and the step is 0.2.
    results = small_matrix(seed)
    assert len(results) + len(results[0]) <= 20 and item_response_theory.RATE <= 0.2
    ability = [0.0] * len(results)
    difficulty = [0.0] * len(results[0])
    before = item_response_theory.log_likelihood(results, ability, difficulty)
    assert math.isclose(before, reference_likelihood(results, ability, difficulty), rel_tol=1e-9, abs_tol=1e-9)
    for _ in range(60):
        item_response_theory.step(results, ability, difficulty)
        after = item_response_theory.log_likelihood(results, ability, difficulty)
        assert after >= before - 1e-9
        assert math.isclose(after, reference_likelihood(results, ability, difficulty), rel_tol=1e-9, abs_tol=1e-9)
        assert all(abs(value) <= item_response_theory.LIMIT for value in ability + difficulty)
        before = after


@given(seeds)
@settings(deadline=None, max_examples=40)
def test_a_step_moves_each_value_along_the_slope_of_the_likelihood(seed):
    results = small_matrix(seed)
    prng = Prng(seed)
    ability = [prng.next_double() * 2 - 1 for _ in results]
    difficulty = [prng.next_double() * 2 - 1 for _ in results[0]]
    moved_ability, moved_difficulty = list(ability), list(difficulty)
    item_response_theory.step(results, moved_ability, moved_difficulty)
    h = 1e-5
    for s in range(len(ability)):
        up = reference_likelihood(results, ability[:s] + [ability[s] + h] + ability[s + 1:], difficulty)
        down = reference_likelihood(results, ability[:s] + [ability[s] - h] + ability[s + 1:], difficulty)
        assert math.isclose((moved_ability[s] - ability[s]) / item_response_theory.RATE, (up - down) / (2 * h), abs_tol=1e-5)
    for k in range(len(difficulty)):
        up = reference_likelihood(results, ability, difficulty[:k] + [difficulty[k] + h] + difficulty[k + 1:])
        down = reference_likelihood(results, ability, difficulty[:k] + [difficulty[k] - h] + difficulty[k + 1:])
        assert math.isclose((moved_difficulty[k] - difficulty[k]) / item_response_theory.RATE, (up - down) / (2 * h), abs_tol=1e-5)


@given(st.integers(1, 8), st.integers(1, 12), seeds)
@settings(deadline=None, max_examples=40)
def test_on_a_complete_matrix_ability_follows_the_raw_score(systems, tasks, seed):
    # With every system given every task, each step moves an ability by a quantity that depends only
    # on the system's number of passes and its present ability, and grows with both.
    prng = Prng(seed)
    results = [[prng.next_int(2) for _ in range(tasks)] for _ in range(systems)]
    ability = [0.0] * systems
    difficulty = [0.0] * tasks
    for _ in range(80):
        item_response_theory.step(results, ability, difficulty)
    for a in range(systems):
        for b in range(systems):
            if sum(results[a]) == sum(results[b]):
                assert math.isclose(ability[a], ability[b], abs_tol=1e-9)  # the same sums in another order
            elif sum(results[a]) > sum(results[b]):
                assert ability[a] >= ability[b] - 1e-9
    # The same holds for tasks, turned round: more passes, lower difficulty.
    passes = [sum(results[s][k] for s in range(systems)) for k in range(tasks)]
    for a in range(tasks):
        for b in range(tasks):
            if passes[a] > passes[b]:
                assert difficulty[a] <= difficulty[b] + 1e-9


def best_fit(results: list[list[int]]) -> tuple[list[float], list[float]]:
    """The values of largest likelihood inside the limits, found another way: improve one value at a
    time, each by bisection on the sign of its slope."""
    limit = item_response_theory.LIMIT
    ability = [0.0] * len(results)
    difficulty = [0.0] * len(results[0])

    def slope_ability(s: int, value: float) -> float:
        return sum(x - 1.0 / (1.0 + math.exp(difficulty[k] - value)) for k, x in enumerate(results[s]) if x >= 0)

    def slope_difficulty(k: int, value: float) -> float:
        return -sum(row[k] - 1.0 / (1.0 + math.exp(value - ability[s])) for s, row in enumerate(results) if row[k] >= 0)

    def solve(slope) -> float:
        lo, hi = -limit, limit
        if slope(lo) <= 0:
            return lo
        if slope(hi) >= 0:
            return hi
        for _ in range(60):
            mid = (lo + hi) / 2
            lo, hi = (mid, hi) if slope(mid) > 0 else (lo, mid)
        return (lo + hi) / 2

    for _ in range(400):
        for s in range(len(ability)):
            ability[s] = solve(lambda value: slope_ability(s, value))
        for k in range(len(difficulty)):
            difficulty[k] = solve(lambda value: slope_difficulty(k, value))
    return ability, difficulty


MATRICES = {
    "clean": ["11000101", "11011111", "00000100", "11110101", "01010000", "11010110"],
    "subsets": ["0100101101", ".1.1..00.1", "1101111111", "1.1.10..0.", "1001001000", "1111001111"],
    "everyone passes": ["110100101", "110111111", "000100100", "111110101", "010110000", "110110110"],
    "mislabelled": ["110000101", "110011111", "000100100", "111010101", "010110000", "110110110"],
}


def fitted(rows: list[str]) -> tuple[list[list[int]], list[float], list[float]]:
    results = item_response_theory.read_matrix(rows)
    t = Tracer.none()
    table = t.table("results", [""] * (len(rows) + 1), [""] * (len(rows[0]) + 2))
    ability, difficulty = item_response_theory.fit(results, table, t.plot("chart", ["log likelihood"]), t)
    return results, ability, difficulty


def test_the_fit_reaches_the_best_values_on_the_lesson_matrices():
    for name, rows in MATRICES.items():
        results, ability, difficulty = fitted(rows)
        best_ability, best_difficulty = best_fit(results)
        best = reference_likelihood(results, best_ability, best_difficulty)
        reached = reference_likelihood(results, ability, difficulty)
        assert best - 0.05 <= reached <= best + 1e-6, name
        # Only differences are pinned down: compare each ability with the mean difficulty.
        shift = sum(difficulty) / len(difficulty) - sum(best_difficulty) / len(best_difficulty)
        if name != "everyone passes":  # there one difficulty has no best value, and it drags the mean
            assert all(abs(a - b - shift) < 0.25 for a, b in zip(ability, best_ability)), name


def test_what_the_lesson_matrices_show():
    # Different subsets: B and D both passed 3 of 5, D on the harder tasks.
    results, ability, difficulty = fitted(MATRICES["subsets"])
    assert ability[3] - ability[1] > 2.0
    # Everyone passes task 4: its difficulty is stopped at the limit, and nothing else is.
    results, ability, difficulty = fitted(MATRICES["everyone passes"])
    assert difficulty[3] == -item_response_theory.LIMIT
    assert all(abs(value) < item_response_theory.LIMIT for value in ability + difficulty[:3] + difficulty[4:])
    # The mislabelled task fits worst by a wide margin; in the clean matrix nothing fits badly.
    results, ability, difficulty = fitted(MATRICES["mislabelled"])
    fits = [item_response_theory.misfit(results, ability, difficulty, k) for k in range(len(difficulty))]
    assert fits.index(max(fits)) == 3 and fits[3] > 2.0 and sorted(fits)[-2] < 1.5
    results, ability, difficulty = fitted(MATRICES["clean"])
    assert max(item_response_theory.misfit(results, ability, difficulty, k) for k in range(len(difficulty))) < 2.0


@given(seeds)
@settings(deadline=None, max_examples=25)
def test_sorted_table_holds_the_same_results_in_fitted_order(seed):
    m = pass_fail_matrix(Prng(seed))
    trace = traced(item_response_theory, m)
    results = item_response_theory.read_matrix(m["matrix"])
    systems, tasks = len(results), len(results[0])
    made = {e["id"]: e for e in trace if e["op"] == "grid.new"}
    rows = [m["systems"].index(label) for label in made["sorted"]["row_labels"][:systems]]
    columns = [int(label[1:]) - 1 for label in made["sorted"]["col_labels"][:tasks]]
    assert sorted(rows) == list(range(systems)) and sorted(columns) == list(range(tasks))
    shown = cells(trace, "sorted")
    for r, s in enumerate(rows):
        for c, k in enumerate(columns):
            assert shown.get((r, c)) == (None if results[s][k] < 0 else results[s][k])
        given_tasks = [x for x in results[s] if x >= 0]
        assert shown[(r, tasks)] == f"{sum(given_tasks)}/{len(given_tasks)}"
    abilities = [shown[(r, tasks + 1)] for r in range(systems)]
    difficulties = [shown[(systems, c)] for c in range(tasks)]
    assert abilities == sorted(abilities, reverse=True) and difficulties == sorted(difficulties)
    likelihood = [e["y"] for e in trace if e["op"] == "plot.add"]
    assert all(later >= earlier - 1e-9 for earlier, later in zip(likelihood, likelihood[1:]))


# -- contamination check -----------------------------------------------------------------


def fnv1a(data: bytes) -> int:
    h = 2166136261
    for byte in data:
        h = ((h ^ byte) * 16777619) % 2**32
    return h


@given(seeds)
def test_ngram_keys_and_words(seed):
    c = corpus_and_benchmark(Prng(seed))
    for text in c["corpus"] + [item["text"] for item in c["items"]]:
        words = contamination_check.split_words(text)
        assert words == text.split()
        for n in (1, 2, c["n"]):
            for first in range(len(words) - n + 1):
                joined = " ".join(words[first:first + n])
                assert contamination_check.run_of_words(words, first, n) == joined
                assert contamination_check.ngram_key(words, first, n) == fnv1a(joined.encode("ascii")) % 2**31
    assert contamination_check.short(0x1234ABCD) == "abcd"


@given(seeds)
@settings(deadline=None)
def test_overlap_scores_match_sets_of_word_tuples(seed):
    c = corpus_and_benchmark(Prng(seed))
    n = c["n"]

    def ngrams(text: str) -> list[tuple[str, ...]]:
        words = text.split()
        return [tuple(words[i:i + n]) for i in range(len(words) - n + 1)]

    corpus = {gram for document in c["corpus"] for gram in ngrams(document)}
    everything = corpus | {gram for item in c["items"] for gram in ngrams(item["text"])}
    keys = {fnv1a(" ".join(gram).encode("ascii")) % 2**31 for gram in everything}
    assume(len(keys) == len(everything))  # two different runs with one hash would count as found
    trace = traced(contamination_check, c)
    shown = cells(trace, "benchmark")
    marked = marks(trace, "benchmark")
    stored = [e for e in trace if e["op"] == "buckets.put"]
    assert len(stored) == len(corpus) and all(e["bucket"] == e["key"] % c["buckets"] for e in stored)
    # Every n-gram named on the way is one the text really has, and each one stored or looked up is named.
    named = [tuple(e["value"].split()) for e in trace if e["op"] == "var" and e["name"] == "n-gram"]
    assert set(named) <= everything
    assert len(named) == len(corpus) + sum(len(ngrams(item["text"])) for item in c["items"])
    flagged = []
    for i, item in enumerate(c["items"]):
        grams = ngrams(item["text"])
        found = sum(1 for gram in grams if gram in corpus)
        assert (shown[(i, 0)], shown[(i, 1)]) == (len(grams), found)
        assert shown[(i, 2)] == (100 * found // len(grams) if grams else 0)
        flag = len(grams) > 0 and Fraction(found, len(grams)) >= Fraction(c["threshold"], 100)
        flagged.append(flag)
        assert (shown.get((i, 3)) == "flag") == flag
        assert shown[(i, 4)] == ("yes" if item["passed"] == 1 else "no")
        wrong = (flag and item["origin"] == "new") or (not flag and item["origin"] != "new")
        assert (marked.get((i, 3)) == "frontier") == wrong
    passed = [item["passed"] for item in c["items"]]
    assert last_var(trace, "passed, flagged items") == (f"{sum(p for p, f in zip(passed, flagged) if f)} of "
                                                         f"{sum(flagged)}")
    assert last_var(trace, "passed, other items") == (f"{sum(p for p, f in zip(passed, flagged) if not f)} of "
                                                       f"{len(flagged) - sum(flagged)}")
    if c["canary"] != "":
        holders = [d + 1 for d, document in enumerate(c["corpus"]) if c["canary"] in document.split()]
        assert last_var(trace, "canary string") == (f"in document {holders[0]}" if holders else "not in the corpus")


def test_a_reworded_copy_is_missed_by_long_runs_and_caught_by_short_ones():
    item = "a farmer has twelve sheep and sells five how many sheep are left"
    document = "forum question a farmer has twelve sheep and then sells five how many sheep are left"
    for n, expected in ((8, 0), (4, 7), (3, 9)):
        t = Tracer.none()
        seen = t.buckets("set", 16)
        contamination_check.index_corpus([document], n, seen, t)
        total, found = contamination_check.overlap(item, n, seen, t)
        assert (total, found) == (13 - n + 1, expected)


# -- reflexion ---------------------------------------------------------------------------


def reference_episode(pulls, with_lessons, capacity, error, max_attempts, prng) -> tuple[int, list[list[int]]]:
    """The loop again with a dictionary for the memory. Returns the attempt that passed (0 for none)
    and the choices of every attempt."""
    memory: dict[int, int] = {}  # step -> way to avoid, oldest lesson first
    history = []
    for attempt in range(1, max_attempts + 1):
        choices = []
        for step, pull in enumerate(pulls):
            tempted = prng.next_int(100) < pull
            choices.append(1 - memory[step] if step in memory else int(tempted))
        history.append(choices)
        if 1 not in choices:
            return attempt, history
        blamed, avoid = choices.index(1), 1
        if error > 0 and prng.next_int(100) < error:
            innocent = [step for step, choice in enumerate(choices) if choice == 0]
            if innocent:
                blamed, avoid = innocent[prng.next_int(len(innocent))], 0
        if with_lessons:
            memory.pop(blamed, None)
            memory[blamed] = avoid
            if capacity > 0 and len(memory) > capacity:
                del memory[next(iter(memory))]
    return 0, history


@given(seeds)
@settings(deadline=None)
def test_episodes_match_a_dictionary_model(seed):
    r = task_with_pitfalls(Prng(seed))
    pulls = [step["pull"] for step in r["steps"]]
    for with_lessons in (True, False):
        expected, _ = reference_episode(pulls, with_lessons, r["capacity"], r["evaluator_error"], r["max_attempts"],
                                        Prng(r["seed"]))
        assert reflexion.episode(pulls, with_lessons, r["capacity"], r["evaluator_error"], r["max_attempts"],
                                 Prng(r["seed"])) == expected


@given(seeds)
@settings(deadline=None)
def test_the_shown_episode_and_the_chart_match_the_model(seed):
    r = task_with_pitfalls(Prng(seed))
    pulls = [step["pull"] for step in r["steps"]]
    with_lessons = r["mode"] == "lessons"
    expected, history = reference_episode(pulls, with_lessons, r["capacity"], r["evaluator_error"], r["max_attempts"],
                                          Prng(r["seed"]))
    trace = traced(reflexion, r)
    shown = cells(trace, "attempts")
    assert [[int(shown[(row, step)] == "bad") for step in range(len(pulls))] for row in range(len(history))] == history
    assert last_var(trace, "attempt") == (expected if expected > 0 else r["max_attempts"])
    # The chart: episodes solved within k attempts, from the same seeds, by the model.
    master = Prng(r["seed"])
    solved = {True: Counter(), False: Counter()}
    for _ in range(r["episodes"]):
        episode_seed = master.next_int(1000000000)
        for lessons in (True, False):
            solved[lessons][reference_episode(pulls, lessons, r["capacity"], r["evaluator_error"], r["max_attempts"],
                                              Prng(episode_seed))[0]] += 1
    for lessons, series in ((True, "with lessons"), (False, "blind retries")):
        points = [e["y"] for e in trace if e["op"] == "plot.add" and e["series"] == series]
        within = [sum(solved[lessons][k] for k in range(1, upto + 1)) for upto in range(1, r["max_attempts"] + 1)]
        assert len(points) == r["max_attempts"]
        assert all(math.isclose(y, 100.0 * count / r["episodes"]) for y, count in zip(points, within))


@given(seeds)
@settings(deadline=None)
def test_with_an_honest_evaluator_and_room_for_every_lesson_each_pitfall_is_met_once(seed):
    r = task_with_pitfalls(Prng(seed))
    pulls = [step["pull"] for step in r["steps"]]
    pitfalls = sum(1 for pull in pulls if pull > 0)
    result = reflexion.episode(pulls, True, 0, 0, pitfalls + 1, Prng(r["seed"]))
    assert 1 <= result <= pitfalls + 1


@given(seeds)
@settings(deadline=None)
def test_lessons_from_an_honest_evaluator_never_lose_to_blind_retries_on_the_same_draws(seed):
    # With no misdiagnosis a lesson only ever removes a wrong choice, and both loops make the same
    # draws in every attempt, so whenever the blind attempt passes the one with lessons passes too.
    r = task_with_pitfalls(Prng(seed))
    pulls = [step["pull"] for step in r["steps"]]
    blind = reflexion.episode(pulls, False, r["capacity"], 0, r["max_attempts"], Prng(r["seed"]))
    lessons = reflexion.episode(pulls, True, r["capacity"], 0, r["max_attempts"], Prng(r["seed"]))
    assert blind == 0 or 1 <= lessons <= blind


@given(st.integers(0, 4), st.lists(st.tuples(st.integers(0, 5), st.integers(0, 1)), max_size=30))
def test_memory_keeps_the_newest_lesson_for_a_step_and_no_more_than_its_capacity(capacity, lessons):
    memory = reflexion.Memory(capacity)
    model: dict[int, int] = {}
    live_rows: dict[int, int] = {}
    for row, (step, avoid) in enumerate(lessons):
        dropped = memory.learn(step, avoid, row)
        gone = []
        if step in model:
            gone.append(live_rows.pop(step))
            del model[step]
        model[step] = avoid
        live_rows[step] = row
        if capacity > 0 and len(model) > capacity:
            oldest = next(iter(model))
            gone.append(live_rows.pop(oldest))
            del model[oldest]
        assert dropped == gone
        assert list(zip(memory.steps, memory.avoid)) == list(model.items())
        assert all(memory.lesson_for(s) == model.get(s, reflexion.NO_LESSON) for s in range(6))


@given(st.lists(st.integers(0, 1), min_size=1, max_size=8), seeds)
def test_evaluator_names_the_first_wrong_step_unless_it_errs(choices, seed):
    assert reflexion.evaluate(choices, 0, Prng(seed)) == ((choices.index(1), 1) if 1 in choices else (-1, 0))
    step, avoid = reflexion.evaluate(choices, 100, Prng(seed))
    if 1 not in choices:
        assert (step, avoid) == (-1, 0)
    elif 0 in choices:
        assert choices[step] == 0 and avoid == 0  # always wrong: it blames a step that was done right
    else:
        assert (step, avoid) == (0, 1)  # nothing innocent to blame


# -- hedged requests ---------------------------------------------------------------------


@given(st.lists(st.integers(0, 500), min_size=1, max_size=60), st.integers(0, 100))
def test_percentile_is_the_smallest_value_with_that_share_at_or_below_it(values, p):
    expected = min(v for v in values if 100 * sum(1 for x in values if x <= v) >= p * len(values))
    assert hedged_requests.percentile(values, p) == expected


def race(first: int, second: int, delay: int) -> int:
    """Run the clock forward a millisecond at a time and report when an answer first arrives."""
    sent_second = None
    now = 0
    while True:
        if now == first:
            return now
        if sent_second is not None and now == sent_second + second:
            return now
        if delay >= 0 and now == delay and sent_second is None:
            sent_second = now  # nothing has answered by the deadline
        now += 1


@given(st.integers(1, 300), st.integers(1, 300), st.integers(-1, 120))
def test_hedged_latency_matches_a_clock_simulation(first, second, delay):
    assert hedged_requests.hedged(first, second, delay) == race(first, second, delay)
    assert hedged_requests.hedged(first, second, delay) <= first


@given(seeds)
@settings(deadline=None)
def test_summary_and_chart_match_a_replay(seed):
    h = requests_to_a_service(Prng(seed))
    n, service = h["requests"], h["service"]
    prng = Prng(h["seed"])
    first, second = [], []
    for i in range(n):
        for copies in (first, second):
            slow = prng.next_int(100) < service["slow_percent"] or h["slow_period_from"] <= i < h["slow_period_to"]
            lo, hi = (service["slow_from"], service["slow_to"]) if slow else (service["fast_from"], service["fast_to"])
            copies.append(lo + prng.next_int(hi - lo + 1))
    delay = h["hedge_delay"]
    if h["hedge_percentile"] > 0:
        delay = sorted(first)[max(math.ceil(h["hedge_percentile"] * n / 100), 1) - 1]
    raced = [race(a, b, delay) for a, b in zip(first, second)]
    trace = traced(hedged_requests, h)
    assert last_var(trace, "hedge delay (ms)") == (None if delay == -1 else delay)

    def nearest_rank(values: list[int], p: int) -> int:
        return sorted(values)[max(math.ceil(p * len(values) / 100), 1) - 1]

    shown = cells(trace, "summary")
    assert [shown[(0, c)] for c in range(4)] == [nearest_rank(first, 50), nearest_rank(first, 95), nearest_rank(first, 99), n]
    charted: dict[str, list[tuple[int, float]]] = {}
    for e in trace:
        if e["op"] == "plot.add":
            charted.setdefault(e["series"], []).append((e["x"], e["y"]))
    assert charted["without hedging"] == [(p, nearest_rank(first, p)) for p in hedged_requests.CHARTED]
    assert hedged_requests.CHARTED == sorted(hedged_requests.CHARTED) and hedged_requests.CHARTED[-1] == 100
    if delay == -1:
        assert "with hedging" not in charted and (1, 0) not in shown
        return
    extra = sum(1 for x in first if x > delay)
    assert [shown[(1, c)] for c in range(4)] == [nearest_rank(raced, 50), nearest_rank(raced, 95),
                                                 nearest_rank(raced, 99), n + extra]
    assert charted["with hedging"] == [(p, nearest_rank(raced, p)) for p in hedged_requests.CHARTED]
    # Hedging never makes a request slower, so no percentile goes up.
    assert all(shown[(1, c)] <= shown[(0, c)] for c in range(3))
    assert all(hedged[1] <= plain[1] for hedged, plain in zip(charted["with hedging"], charted["without hedging"]))
    # Hedging after the p-th percentile sends a second copy for at most 100 - p percent of requests.
    if h["hedge_percentile"] > 0:
        assert 100 * extra <= (100 - h["hedge_percentile"]) * n


def test_hedging_cuts_the_tail_for_a_few_percent_more_load():
    lesson_input = json.loads((CATALOG / "agents/hedged-requests/inputs/hedge-after-p95.json").read_text())
    trace = traced(hedged_requests, lesson_input)
    shown = cells(trace, "summary")
    assert shown[(1, 2)] * 2 < shown[(0, 2)]  # the 99th percentile more than halves
    assert shown[(1, 0)] == shown[(0, 0)]  # the median does not move
    assert shown[(1, 3)] <= shown[(0, 3)] * 1.05


# -- semantic cache ----------------------------------------------------------------------


words_of_a_question = st.lists(st.sampled_from(["list", "delete", "the", "files", "in", "2023", "2024"]), max_size=7)


@given(words_of_a_question, words_of_a_question)
def test_similarity_is_the_cosine_of_word_counts_rounded_down(a, b):
    vocabulary: list[str] = []
    va = semantic_cache.embed(" ".join(a), vocabulary)
    vb = semantic_cache.embed(" ".join(b), vocabulary)
    ca, cb = Counter(a), Counter(b)
    assert va == [ca[word] for word in vocabulary[:len(va)]] and vb == [cb[word] for word in vocabulary]
    product = sum(ca[word] * cb[word] for word in ca)
    assert semantic_cache.dot(va, vb) == product
    lengths = sum(v * v for v in ca.values()) * sum(v * v for v in cb.values())
    expected = math.isqrt(10000 * product * product // lengths) if lengths > 0 else 0
    assert semantic_cache.similarity(va, vb) == semantic_cache.similarity(vb, va) == expected
    assert 0 <= expected <= 100 and (expected == 100) == (lengths > 0 and product * product == lengths)


def cosine_squared(a: Counter, b: Counter) -> Fraction:
    lengths = sum(v * v for v in a.values()) * sum(v * v for v in b.values())
    product = sum(a[word] * b[word] for word in a)
    return Fraction(product * product, lengths) if lengths > 0 else Fraction(0)


@given(seeds)
@settings(deadline=None)
def test_cache_decisions_match_a_model_with_exact_cosines(seed):
    q = questions_over_time(Prng(seed))
    threshold = Fraction(q["threshold"], 100)
    entries = []  # (request, counts, answer, expires)
    calls = saved = wrong = 0
    expected = []
    for i, request in enumerate(q["requests"]):
        counts = Counter(request["question"].split())
        live = [entry for entry in entries if entry[3] is None or entry[3] > request["at"]]
        best = max(live, key=lambda entry: (cosine_squared(counts, entry[1]), -entry[0]), default=None)
        if best is not None and cosine_squared(counts, best[1]) > 0 and cosine_squared(counts, best[1]) >= threshold**2:
            saved += 1
            wrong += best[2] != request["answer"]
            expected.append(f"#{best[0] + 1}")
        else:
            calls += 1
            entries.append((i, counts, request["answer"], request["at"] + q["ttl"] if q["ttl"] > 0 else None))
            expected.append("call")
    trace = traced(semantic_cache, q)
    shown = cells(trace, "similarity")
    served = len(q["requests"])
    assert [shown[(i, served)] for i in range(served)] == expected
    assert (last_var(trace, "model calls"), last_var(trace, "calls saved"), last_var(trace, "wrong answers served")) == (
        calls, saved, wrong)
    assert calls + saved == served and wrong <= saved
    # Every similarity shown is to an entry stored by an earlier request that reached the model.
    for (i, j), value in shown.items():
        if j < served:
            assert j < i and expected[j] == "call"
            if value != "old":
                stored = Counter(q["requests"][j]["question"].split())
                assert value == math.isqrt(int(10000 * cosine_squared(Counter(q["requests"][i]["question"].split()), stored)))


def test_no_threshold_separates_a_paraphrase_from_a_decisive_word():
    vocabulary: list[str] = []
    stored = semantic_cache.embed("what was the revenue in 2023", vocabulary)
    other_year = semantic_cache.embed("what was the revenue in 2024", vocabulary)
    asked = semantic_cache.embed("how do i reset my password", vocabulary)
    reworded = semantic_cache.embed("how can i reset my password", vocabulary)
    assert semantic_cache.similarity(other_year, stored) == semantic_cache.similarity(reworded, asked) == 83


# -- workspace snapshots -----------------------------------------------------------------


def flat(spec: dict, path: str, found: dict[str, int]) -> dict[str, int]:
    """A workspace as a plain dictionary from path to version."""
    if "children" not in spec:
        found[path] = 1
        return found
    for child in spec["children"]:
        flat(child, child["name"] if path == "" else f"{path}/{child['name']}", found)
    return found


def count_entries(spec: dict) -> int:
    return 1 + sum(count_entries(child) for child in spec.get("children", []))


@given(seeds)
@settings(deadline=None)
def test_workspace_matches_full_copies_and_old_snapshots_never_change(seed):
    w = scripted_steps(Prng(seed))
    t = Tracer.none()
    workspace = workspace_snapshots.Workspace(t, w["workspace"])
    # The model: a dictionary for the workspace, and a whole copy of it for each snapshot.
    model = flat(w["workspace"], "", {})
    copies: list[dict[str, int]] = []
    total = count_entries(w["workspace"])

    def files_of(entry) -> dict[str, int]:
        found: list[tuple[str, int]] = []
        workspace.files(entry, "", found)
        return dict(found)

    def check() -> None:
        assert files_of(workspace.current) == model
        assert [files_of(root) for root in workspace.snapshots] == copies
        reached = set()

        def walk(entry) -> None:
            if id(entry) not in reached:
                reached.add(id(entry))
                for child in entry.children or []:
                    walk(child)

        for root in workspace.snapshots + [workspace.current]:
            walk(root)
        # Nothing reachable has been released, and after a rewind nothing unreachable is kept.
        assert reached <= {id(entry) for entry in workspace.all}
        return len(reached)

    for step in w["steps"]:
        if step["do"] == "rewind":
            if step["keep"]:
                number = workspace.snapshot()
                if number == len(copies):
                    copies.append(dict(model))
                assert copies[number] == model
            workspace.rewind(step["to"])
            model = dict(copies[step["to"]])
            assert check() == len(workspace.all)
            continue
        number = workspace.snapshot()
        if number == len(copies):
            copies.append(dict(model))
        assert copies[number] == model
        workspace.begin_step()
        if step["do"] == "write":
            for path in step["paths"]:
                workspace.write(path.split("/"))
                model[path] += 1
            # One new entry for every file written and every directory above one of them.
            above = {path.rsplit("/", k)[0] for path in step["paths"] for k in range(1, path.count("/") + 1)}
            assert len(workspace.fresh) == len(step["paths"]) + len(above) + 1
            assert workspace.count(workspace.current) == total
        check()


def gather(node: int, children: dict[int, list[int]], found: set[int]) -> None:
    if node not in found:
        found.add(node)
        for child in children.get(node, []):
            gather(child, children, found)


@given(seeds)
@settings(deadline=None)
def test_trace_draws_a_tree_in_which_nothing_live_points_at_a_released_node(seed):
    w = scripted_steps(Prng(seed))
    trace = traced(workspace_snapshots, w)
    live: set[int] = set()
    children: dict[int, list[int]] = {}
    held: dict[str, int] = {}  # the root each snapshot holds, by the name written beside it, and the head
    for e in trace:
        if e["op"] == "nodes.add":
            live.add(e["node"])
        elif e["op"] == "nodes.children":
            # A snapshot's tree never changes: once a root is named, nothing under it gets new children.
            under: set[int] = set()
            for root in (node for name, node in held.items() if name != "head"):
                gather(root, children, under)
            assert e["node"] not in under
            children[e["node"]] = e["children"]
        elif e["op"] == "nodes.note" and e["text"].startswith("s"):
            assert e["text"] == f"s{len(held) - 1}"  # numbered in the order taken; a snapshot never moves
            held[e["text"]] = e["node"]
        elif e["op"] == "nodes.pointer":
            assert e["name"] == "head"
            held["head"] = e["node"]
        elif e["op"] == "nodes.free":
            live.discard(e["node"])
    reached: set[int] = set()

    def walk(node: int) -> None:
        if node not in reached:
            reached.add(node)
            for child in children.get(node, []):
                walk(child)

    for node in held.values():
        walk(node)
    assert reached <= live
    table = cells(trace, "cost")
    rows = 1 + max((r for r, _ in table), default=-1)
    writes = [step for step in w["steps"] if step["do"] == "write"]
    assert rows == len(writes)
    total = count_entries(w["workspace"])
    for row, step in enumerate(writes):
        assert table[(row, 0)] == len(step["paths"]) and table[(row, 2)] == total and table[(row, 1)] <= total
    assert last_var(trace, "entries copied in all") == sum(table[(row, 1)] for row in range(rows))
    assert last_var(trace, "full copies would be") == total * rows
    sent = [e for e in trace if e["op"] == "grid.add_row" and e["id"] == "sent messages"]
    assert len(sent) == sum(1 for step in w["steps"] if step["do"] == "send")
