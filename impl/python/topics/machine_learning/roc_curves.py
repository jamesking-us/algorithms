"""ROC curves, AUC and precision-recall: how good is a classifier's score at putting positives above negatives?

Every example has a score and a true class. A threshold turns scores into answers: at or above it, "positive".
Lowering the threshold from the top score to the bottom one lets the examples in one at a time, and each step
moves the true positive rate (the share of positives let in) or the false positive rate (the share of negatives
let in). The ROC curve plots one against the other; the area under it (AUC) is computed by the trapezoid rule and
checked against its other meaning: the share of positive-negative pairs that the scores put in the right order.
"""

from algoviz import Prng, Tracer


def make_scores(prng: Prng, count: int, mean: float, spread: float, step: int) -> list[int]:
    """Scores from 0 to 100, scattered around a mean, rounded to a multiple of `step`. A stand-in classifier."""
    scores = []
    for _ in range(count):
        value = mean + spread * prng.next_gaussian()
        value = 0.0 if value < 0.0 else (100.0 if value > 100.0 else value)
        whole = int(value + 0.5)
        scores.append((whole + step // 2) // step * step)
    return scores


def ranked(scores: list[int], positive: list[bool]) -> list[int]:
    """The examples from the highest score to the lowest; on a tie positives first, then by number."""
    order = list(range(len(scores)))
    order.sort(key=lambda k: (-scores[k], 0 if positive[k] else 1, k))
    return order


def pair_auc(scores: list[int], positive: list[bool]) -> float:
    """The other meaning of AUC: the share of (positive, negative) pairs where the positive scores higher, a tie
    counting one half. Every pair is compared."""
    halves = 0
    pairs = 0
    for p in range(len(scores)):
        if not positive[p]:
            continue
        for n in range(len(scores)):
            if positive[n]:
                continue
            pairs += 1
            if scores[p] > scores[n]:
                halves += 2
            elif scores[p] == scores[n]:
                halves += 1
    return halves / (2.0 * pairs)


def run(input: dict, t: Tracer) -> None:
    prng = Prng(input["seed"])
    step = input["step"]
    scores = make_scores(prng, input["positives"], input["positive_mean"], input["spread"], step)
    scores += make_scores(prng, input["negatives"], input["negative_mean"], input["spread"], step)
    positive = [k < input["positives"] for k in range(len(scores))]
    total_positive = input["positives"]
    total_negative = input["negatives"]
    t.legend("done", "True positive (let in)")
    t.legend("rejected", "False positive (let in)")

    order = ranked(scores, positive)
    bars = t.labelled_array("scores", [scores[k] for k in order], ["+" if positive[k] else "-" for k in order])
    roc = t.plane("ROC curve", input["plane"])
    roc.path("chance", [(0.0, 0.0), (1.0, 1.0)], False, "visited")
    roc.path("ROC", [(0.0, 0.0)], False, "path")
    curve = [(0.0, 0.0)]
    chart = t.plot("precision-recall", ["precision"], "recall", "precision", y_range=(0, 1))
    chart.reference("share of positives", total_positive / (total_positive + total_negative))

    true_positives = 0
    false_positives = 0
    area = 0.0
    i = 0
    while i < len(order):
        threshold = scores[order[i]]
        t.set("threshold", threshold)
        # Everything scoring at least the threshold is let in together: tied examples move as one.
        while i < len(order) and scores[order[i]] == threshold:
            if positive[order[i]]:
                true_positives += 1
                bars.mark(i, "done")
            else:
                false_positives += 1
                bars.mark(i, "rejected")
            i += 1
        bars.pointer("threshold", i - 1)
        t.set("true positives", true_positives)
        t.set("false positives", false_positives)
        x = false_positives / total_negative
        y = true_positives / total_positive
        area += (x - curve[-1][0]) * (y + curve[-1][1]) / 2.0
        curve.append((x, y))
        roc.extend("ROC", x, y)
        chart.add("precision", true_positives / total_positive, true_positives / (true_positives + false_positives))

    roc.path("area", curve + [(1.0, 0.0)], True, "path", True)
    t.set("AUC by trapezoids", area)
    pairs = pair_auc(scores, positive)
    t.set("AUC by pairs", pairs)
    t.note(f"The area under the curve is the share of positive-negative pairs the scores put in order, a tie counting half: {total_positive * total_negative} pairs, the same number both ways")
    if total_negative >= 4 * total_positive:
        t.note(f"With {total_negative} negatives to {total_positive} positives a small false positive rate is still many false positives: the ROC curve looks good while precision falls towards the share of positives")
    elif area < 0.6:
        t.note("The curve hugs the diagonal: the scores barely separate the classes, and the area is near one half")
