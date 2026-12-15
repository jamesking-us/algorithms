"""Sampling the next token: temperature reshapes the probabilities, top-k and top-p cut off the unlikely tail, and a random draw picks one."""

import math

from algoviz import Prng, TracedGrid, TracedPlane, Tracer, fmath

# The colours of the outlines drawn for the temperatures being compared.
COLOURS = ["tree", "pivot", "target", "visited"]


def decimal(value: float) -> str:
    """The number to two decimal places without trailing zeros, written the same way in every language."""
    hundredths = math.floor(abs(value) * 100.0 + 0.5)
    text = str(hundredths // 100)
    if hundredths % 100 != 0:
        text += "." + str(hundredths % 100 // 10)
        if hundredths % 10 != 0:
            text += str(hundredths % 10)
    return "-" + text if value < 0.0 and hundredths > 0 else text


def softmax(scores: list[float], temperature: float) -> list[float]:
    """Probabilities in proportion to e^(score / temperature). At temperature 0 the top score takes everything."""
    top = 0
    for i in range(1, len(scores)):
        if scores[i] > scores[top]:
            top = i
    if temperature <= 0.0:
        return [1.0 if i == top else 0.0 for i in range(len(scores))]
    # Subtracting the largest score first keeps exp from overflowing; the common factor cancels in the division.
    return renormalise([fmath.exp((score - scores[top]) / temperature) for score in scores])


def ranked(p: list[float]) -> list[int]:
    """The tokens that still have a chance, most likely first; equally likely ones in table order."""
    order: list[int] = []
    for i in range(len(p)):
        if p[i] > 0.0:
            at = len(order)
            while at > 0 and p[order[at - 1]] < p[i]:
                at -= 1
            order.insert(at, i)
    return order


def top_k(p: list[float], k: int) -> list[float]:
    """Keep only the k most likely tokens."""
    kept = [0.0] * len(p)
    for i in ranked(p)[:k]:
        kept[i] = p[i]
    return renormalise(kept)


def top_p(p: list[float], mass: float) -> list[float]:
    """Keep the smallest set of most likely tokens whose probabilities add up to at least `mass` (the nucleus)."""
    kept = [0.0] * len(p)
    total = 0.0
    for i in ranked(p):
        kept[i] = p[i]
        total += p[i]
        if total >= mass:
            break
    return renormalise(kept)


def renormalise(p: list[float]) -> list[float]:
    """Scale what is left so that it adds up to 1 again."""
    total = 0.0
    for value in p:
        total += value
    return [value / total for value in p]


def pick(p: list[float], draw: float) -> int:
    """The token whose slice of the line from 0 to 1 holds `draw`: slices are laid end to end in table order."""
    chosen = -1
    cumulative = 0.0
    for i in range(len(p)):
        if p[i] > 0.0:
            cumulative += p[i]
            chosen = i
            if draw < cumulative:
                break
    return chosen


def outline(p: list[float]) -> list[tuple[float, float]]:
    """The probabilities as the outline of a bar chart: bar i stands on the stretch from i to i + 1."""
    line = [(0.0, 0.0)]
    for i in range(len(p)):
        line.append((float(i), p[i]))
        line.append((float(i + 1), p[i]))
    line.append((float(len(p)), 0.0))
    return line


def show(table: TracedGrid, label: str, p: list[float]) -> None:
    """Add a row to the table for a distribution; a token that was cut off gets no number."""
    row = table.add_row(label)
    for i in range(len(p)):
        if p[i] > 0.0:
            table.set_real(row, i, p[i])


def cut(plane: TracedPlane, dots: list[int], before: list[float], after: list[float]) -> None:
    """Mark the tokens that a cut-off removed."""
    gone = [dots[i] for i in range(len(before)) if before[i] > 0.0 and after[i] == 0.0]
    if len(gone) > 0:
        plane.mark_all(gone, "rejected")


def run(input: dict, t: Tracer) -> None:
    table = t.grid("scores", input["scores"])
    tokens = input["scores"]["col_labels"]
    n = len(tokens)
    scores = [table.real_value(0, i) for i in range(n)]
    plane = t.plane("distribution", input["plane"])
    dots = [plane.add(i + 0.5, 0.0, tokens[i]) for i in range(n)]
    t.legend("path", "Sampled from")
    t.legend("rejected", "Cut off")

    # The same scores at several temperatures: low sharpens the distribution, high flattens it.
    compared = input["compare"]
    for k in range(len(compared)):
        name = "T = " + decimal(compared[k])
        t.legend(COLOURS[k % len(COLOURS)], name)
        p = softmax(scores, compared[k])
        show(table, name, p)
        plane.path(name, outline(p), state=COLOURS[k % len(COLOURS)])

    # The distribution to draw from: the chosen temperature, then the cut-offs.
    temperature = input["temperature"]
    t.set("temperature", temperature)
    p = softmax(scores, temperature)
    if temperature not in compared:
        show(table, "T = " + decimal(temperature), p)
    plane.path("sampled from", outline(p), state="path")
    k = input["top_k"]
    if 0 < k < n:
        t.set("top-k", k)
        kept = top_k(p, k)
        cut(plane, dots, p, kept)
        p = kept
        show(table, "top-k " + str(k), p)
        plane.path("sampled from", outline(p), state="path")
    mass = input["top_p"]
    if mass < 1.0:
        t.set("top-p", mass)
        kept = top_p(p, mass)
        cut(plane, dots, p, kept)
        p = kept
        show(table, "top-p " + decimal(mass), p)
        plane.path("sampled from", outline(p), state="path")

    # The same prompt, sampled again and again.
    draws = input["draws"]
    if draws == 0:
        return
    prng = Prng(input["seed"])
    outputs = t.table("outputs", ["token"], [str(d + 1) for d in range(draws)])
    tally = table.add_row("times drawn")
    counts = [0] * n
    for d in range(draws):
        draw = prng.next_double()
        t.set("draw", draw)
        chosen = pick(p, draw)
        plane.probe(dots[chosen])
        counts[chosen] += 1
        table.set(tally, chosen, counts[chosen])
        outputs.set_text(0, d, tokens[chosen])
    different = 0
    for count in counts:
        if count > 0:
            different += 1
    t.note(f"{draws} draws from the same scores gave {different} different token" + ("" if different == 1 else "s"))
