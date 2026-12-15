"""Calibrating an LLM judge: compare the judge's pass/fail labels with a human's on the same items. Count
the four combinations in a confusion matrix, then compute raw agreement (the share of items where the two
agree) and Cohen's kappa, which asks how much of that agreement is more than two labellers with these pass
rates would reach by chance."""

from algoviz import Prng, TracedGrid, Tracer

HUMAN, JUDGE = 0, 1  # the rows of the table of labels
PASS, FAIL = 0, 1  # rows and columns of the confusion matrix


def biased_judge(human: list[int], pass_to_fail: int, fail_to_pass: int, prng: Prng) -> list[int]:
    """A stand-in for a model judging each item: it gives the human's label, except that it turns a pass
    into a fail with probability pass_to_fail percent and a fail into a pass with fail_to_pass percent."""
    judge = []
    for label in human:
        flip = prng.next_int(100) < (pass_to_fail if label == 1 else fail_to_pass)
        judge.append(1 - label if flip else label)
    return judge


def confusion(labels: TracedGrid, matrix: TracedGrid) -> list[list[int]]:
    """Count the items by (human label, judge label). Rows are the human's label, columns the judge's."""
    counts = [[0, 0], [0, 0]]
    for item in range(labels.cols()):
        human = PASS if labels.get(HUMAN, item) == 1 else FAIL
        judge = PASS if labels.get(JUDGE, item) == 1 else FAIL
        counts[human][judge] += 1
        matrix.set(human, judge, counts[human][judge])
    return counts


def agreement(counts: list[list[int]]) -> tuple[float, float, float]:
    """Raw agreement, the agreement expected by chance, and Cohen's kappa. Kappa is 0 when both labellers
    always give the same single label, where the formula would divide by zero."""
    n = counts[0][0] + counts[0][1] + counts[1][0] + counts[1][1]
    agree = counts[0][0] + counts[1][1]
    human_pass = counts[0][0] + counts[0][1]
    judge_pass = counts[0][0] + counts[1][0]
    # By chance both say pass with probability (human_pass / n) * (judge_pass / n), and likewise for fail.
    chance = human_pass * judge_pass + (n - human_pass) * (n - judge_pass)  # times n * n
    observed = agree / n
    expected = chance / (n * n)
    if chance == n * n:
        return observed, expected, 0.0
    return observed, expected, (agree * n - chance) / (n * n - chance)


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Agree")
    t.legend("rejected", "Disagree")
    human = input["human"]
    if "judge" in input:
        judge = input["judge"]
    else:
        judge = biased_judge(human, input["pass_to_fail"], input["fail_to_pass"], Prng(input["seed"]))
    labels = t.table("labels", ["human", "judge"], [str(i + 1) for i in range(len(human))])
    for item in range(len(human)):
        labels.set(HUMAN, item, human[item])
        labels.set(JUDGE, item, judge[item])
        labels.mark(JUDGE, item, "done" if judge[item] == human[item] else "rejected")
    matrix = t.table("confusion matrix", ["human: pass", "human: fail"], ["judge: pass", "judge: fail"])
    for row in range(2):
        for column in range(2):
            matrix.set(row, column, 0)
            matrix.mark(row, column, "done" if row == column else "rejected")
    counts = confusion(labels, matrix)
    observed, expected, kappa = agreement(counts)
    t.set("raw agreement", observed)
    t.set("agreement by chance", expected)
    t.set("kappa", kappa)
    n = len(human)
    agree = counts[PASS][PASS] + counts[FAIL][FAIL]
    t.note(f"The judge agrees with the human on {agree} of {n} items. Labellers who pass "
           f"{counts[PASS][PASS] + counts[PASS][FAIL]} and {counts[PASS][PASS] + counts[FAIL][PASS]} of {n} "
           f"would agree on about {int(expected * n + 0.5)} by chance alone")
    if counts[FAIL][PASS] > counts[PASS][FAIL] and counts[FAIL][PASS] * 2 >= counts[FAIL][PASS] + counts[FAIL][FAIL]:
        t.note(f"The judge is lenient: it passes {counts[FAIL][PASS]} of the "
               f"{counts[FAIL][PASS] + counts[FAIL][FAIL]} items the human failed")
