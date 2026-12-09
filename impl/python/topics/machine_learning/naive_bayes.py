"""Naive Bayes: classify by counting how often each feature value occurs with each class, then multiplying."""

from dataclasses import dataclass

from algoviz import TracedGrid, Tracer, fmath


@dataclass
class Layout:
    """Where the counts live. Row 0 of the table counts the examples of each class;
    feature f's value v has the row `first_row[f] + v`, counting the examples of each class that had it."""

    first_row: list[int]
    choices: list[int]  # how many different values each feature can take
    smoothing: int  # added to every count, so that nothing unseen is impossible


def learn(counts: TracedGrid, layout: Layout, example: list[int], label: int) -> None:
    """Training is only counting: add one example to the table."""
    counts.set(0, label, counts.value(0, label) + 1)
    for f in range(len(example)):
        row = layout.first_row[f] + example[f]
        counts.set(row, label, counts.value(row, label) + 1)


def log_score(counts: TracedGrid, t: Tracer, layout: Layout, query: list[int], c: int, name: str) -> float | None:
    """log P(class) plus log P(value | class) for each of the query's values. None if one of them is zero.

    Adding logarithms is multiplying probabilities, without the product shrinking until it underflows.
    """
    examples = sum(counts.value(0, k) for k in range(counts.cols()))
    in_class = counts.get(0, c)
    if in_class == 0:
        return None
    score = fmath.log(in_class / examples)  # the prior: how common the class is
    t.set(name, score)
    for f in range(len(query)):
        seen = counts.get(layout.first_row[f] + query[f], c)
        if seen + layout.smoothing == 0:
            return None
        likelihood = (seen + layout.smoothing) / (in_class + layout.smoothing * layout.choices[f])
        t.set("likelihood", likelihood)
        score += fmath.log(likelihood)
        t.set(name, score)
    return score


def probabilities(scores: list[float | None]) -> list[float]:
    """Turn log scores into probabilities that add up to 1. All zero if every class was ruled out."""
    top: float | None = None
    for score in scores:
        if score is not None and (top is None or score > top):
            top = score
    # Subtracting the largest score first keeps exp away from underflow; the ratios do not change.
    weights = [0.0 if score is None or top is None else fmath.exp(score - top) for score in scores]
    total = 0.0
    for weight in weights:
        total += weight
    return [weight / total if total > 0.0 else 0.0 for weight in weights]


def classify(counts: TracedGrid, t: Tracer, layout: Layout, query: list[int], classes: list[str]) -> int:
    """The class with the highest score, the earlier of two equal ones, or -1 if every class is ruled out."""
    scores: list[float | None] = []
    best = -1
    for c in range(len(classes)):
        score = log_score(counts, t, layout, query, c, "log score for " + classes[c])
        if score is None:
            t.set("log score for " + classes[c], "ruled out by a zero")
        elif best < 0 or score > scores[best]:
            best = c
        scores.append(score)
    shares = probabilities(scores)
    for c in range(len(classes)):
        t.set("P(" + classes[c] + ")", shares[c])
    return best


def run(input: dict, t: Tracer) -> None:
    classes = input["classes"]
    features = input["features"]
    row_labels = ["all"]
    layout = Layout([], [], input["smoothing"])
    for feature in features:
        layout.first_row.append(len(row_labels))
        layout.choices.append(len(feature["values"]))
        row_labels.extend(feature["values"])
    counts = t.table("counts", row_labels, classes)
    t.set("smoothing", layout.smoothing)

    t.note("Count the examples: how often does each value occur with each class?")
    for i in range(len(input["examples"])):
        words = input["examples"][i]
        example = [features[f]["values"].index(words[f]) for f in range(len(features))]
        label = classes.index(words[len(features)])
        t.note("Example " + str(i + 1) + " (" + classes[label] + "): " + ", ".join(words[: len(features)]))
        learn(counts, layout, example, label)
    # Write down the combinations that never occurred: the zeros are what smoothing is for.
    for row in range(counts.rows()):
        for c in range(len(classes)):
            if counts.value(row, c) == 0:
                counts.set(row, c, 0)

    answered = -1
    for q in input["queries"]:
        query = [features[f]["values"].index(q[f]) for f in range(len(features))]
        if answered >= 0:
            counts.mark(0, answered, "idle")
        t.note("Classify: " + ", ".join(q))
        answered = classify(counts, t, layout, query, classes)
        t.set("answer", classes[answered] if answered >= 0 else "none")
        if answered >= 0:
            counts.mark(0, answered, "done")
