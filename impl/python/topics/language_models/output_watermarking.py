"""Watermarking generated text with a green list: before each token is chosen, a hash of the token
before it splits the vocabulary into a green and a red part, and green tokens get a bonus on their
scores. A detector that knows the hash, but not the model, counts the green tokens of a text: far
more of them than chance would give means the text carries the watermark.

The "model" is a scripted table of scores, one column per step: no language model runs here."""

import math

from algoviz import TracedGrid, TracedPlot, Tracer

FNV_OFFSET = 2166136261
FNV_PRIME = 16777619

TOKEN, GREENS = 0, 1  # the rows of the text table


def decimal(value: float) -> str:
    """The number to two decimal places without trailing zeros, written the same way in every language."""
    hundredths = math.floor(abs(value) * 100.0 + 0.5)
    text = str(hundredths // 100)
    if hundredths % 100 != 0:
        text += "." + str(hundredths % 100 // 10)
        if hundredths % 10 != 0:
            text += str(hundredths % 10)
    return "-" + text if value < 0.0 and hundredths > 0 else text


def fnv1a(text: str) -> int:
    """The 32-bit FNV-1a hash of the characters of `text`."""
    h = FNV_OFFSET
    for ch in text:
        h ^= ord(ch)
        h = (h * FNV_PRIME) & 0xFFFFFFFF
    return h


def is_green(key: str, previous: str, token: str, green_percent: int) -> bool:
    """Is `token` on the green list that follows `previous`? The hash decides, so anyone with the key can tell."""
    return fnv1a(key + " " + previous + " " + token) % 100 < green_percent


def square_root(x: float) -> float:
    """Newton's method: replace a guess r by the mean of r and x / r, again and again."""
    if x <= 0.0:
        return 0.0
    r = max(x, 1.0)
    for _ in range(40):
        r = (r + x / r) / 2.0
    return r


def z_score(greens: int, count: int, green_percent: int) -> float:
    """How many standard deviations the green count lies above what unmarked text would give."""
    share = green_percent / 100.0
    expected = count * share
    deviation = square_root(count * share * (1.0 - share))
    return (greens - expected) / deviation


def generate(scores: TracedGrid, vocabulary: list[str], key: str, start: str, bias: int, green_percent: int,
             shown: TracedGrid, t: Tracer) -> list[str]:
    """Pick the top-scoring token at every step. With a bias, green tokens score that much more."""
    text: list[str] = []
    previous = start
    changed = 0
    for step in range(scores.cols()):
        best = -1
        best_score = 0
        plain = 0
        for v in range(len(vocabulary)):
            score = scores.value(v, step)
            if score > scores.value(plain, step):
                plain = v
            if bias > 0 and is_green(key, previous, vocabulary[v], green_percent):
                scores.mark(v, step, "visited")
                score += bias
            if best == -1 or score > best_score:
                best, best_score = v, score
        if bias == 0:
            scores.mark(best, step, "path")
        elif is_green(key, previous, vocabulary[best], green_percent):
            scores.mark(best, step, "done")
        else:
            scores.mark(best, step, "rejected")
        if best != plain:
            changed += 1
            t.set("choices changed by the watermark", changed)
        previous = vocabulary[best]
        text.append(previous)
        shown.set_text(TOKEN, step, previous)
    return text


def detect(text: list[str], key: str, start: str, green_percent: int, threshold: float,
           shown: TracedGrid, chart: TracedPlot, t: Tracer) -> tuple[int, float]:
    """Count the green tokens of a text and score the count. Needs the key and the text, not the model."""
    chart.add("threshold", 1, threshold)
    chart.add("threshold", max(len(text), 2), threshold)
    greens = 0
    z = 0.0
    previous = start
    for i in range(len(text)):
        green = is_green(key, previous, text[i], green_percent)
        if green:
            greens += 1
        shown.set(GREENS, i, greens)
        shown.mark(GREENS, i, "done" if green else "rejected")
        z = z_score(greens, i + 1, green_percent)
        chart.add("z-score", i + 1, z)
        previous = text[i]
    t.set("green tokens", greens)
    t.set("z-score", decimal(z))
    return greens, z


def run(input: dict, t: Tracer) -> None:
    t.legend("visited", "On the green list")
    t.legend("done", "Green token")
    t.legend("rejected", "Red token")
    t.legend("path", "Chosen, no watermark")
    t.legend("frontier", "Swapped afterwards")
    scores = t.grid("scores", input["scores"])
    vocabulary = input["scores"]["row_labels"]
    key = input["key"]
    start = input["start"]
    bias = input["bias"]
    green_percent = input["green_percent"]
    threshold = input["threshold"]
    steps = input["scores"]["col_labels"]
    shown = t.table("text", ["token", "greens so far"], steps)
    chart = t.plot("detector", ["z-score", "threshold"], "tokens read", "z-score")
    t.set("bias", bias)

    text = generate(scores, vocabulary, key, start, bias, green_percent, shown, t)

    # Somebody rewrites a few words before the text reaches the detector.
    for edit in input["edits"]:
        text[edit[0]] = edit[1]
        shown.set_text(TOKEN, edit[0], edit[1])
        shown.mark(TOKEN, edit[0], "frontier")

    greens, z = detect(text, key, start, green_percent, threshold, shown, chart, t)
    count = len(text)
    most = z_score(count, count, green_percent)
    if z >= threshold:
        t.note(f"{greens} of {count} tokens are green: z = {decimal(z)}, at or above {decimal(threshold)}. Watermark detected")
    elif most < threshold:
        t.note(f"{greens} of {count} tokens are green: z = {decimal(z)}. Too short to tell: "
               f"even {count} green tokens out of {count} would only give z = {decimal(most)}")
    else:
        t.note(f"{greens} of {count} tokens are green: z = {decimal(z)}, below {decimal(threshold)}. No watermark detected")
