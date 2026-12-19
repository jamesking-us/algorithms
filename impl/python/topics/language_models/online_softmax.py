"""Online softmax: the softmax of a row of attention scores, and the attention output it weights, computed
in one pass over the scores, a tile at a time. A running maximum keeps every exponent at or below zero; a
running sum and a running output are kept relative to that maximum and rescaled by exp(old - new) whenever
it grows. The whole row of scores is never needed at once, which is what lets tiled attention kernels keep
only one tile in fast memory. The result is checked against the ordinary two-pass computation."""

from algoviz import TracedArray, TracedGrid, Tracer, fmath

MAX, RESCALE, SUM, OUT1, OUT2 = 0, 1, 2, 3, 4  # the columns of the running table
COLUMNS = ["max m", "rescale", "sum l", "out 1", "out 2"]
LARGEST_EXPONENT = 709.0  # exp of anything larger is beyond the largest double, about 1.8e308


def decimal(value: float) -> str:
    """The number to two decimal places without trailing zeros, written the same way in every language."""
    hundredths = int(abs(value) * 100.0 + 0.5)
    text = str(hundredths // 100)
    if hundredths % 100 != 0:
        text += "." + str(hundredths % 100 // 10)
        if hundredths % 10 != 0:
            text += str(hundredths % 10)
    return "-" + text if value < 0.0 and hundredths > 0 else text


def size_of(factor: float) -> str:
    """How big a rescale factor is, for a note."""
    if factor >= 0.01:
        return " = " + decimal(factor)
    if factor == 0.0:
        return ", which is 0 in a double: the earlier terms vanish"
    return ", less than 0.01"


def online_pass(scores: TracedArray, values: TracedGrid, tile: int, running: TracedGrid, t: Tracer) -> tuple[float, float, list[float]]:
    """One pass over the scores, `tile` at a time. Returns the final maximum m, the sum l of exp(score - m)
    and the output o, the sum of exp(score - m) times each value row; the attention output is o / l."""
    n = scores.size()
    m = 0.0
    total = 0.0
    out = [0.0, 0.0]
    rescales = 0
    for start in range(0, n, tile):
        end = min(start + tile, n) - 1
        scores.range("tile", start, end)
        row = running.add_row(f"{start + 1}-{end + 1}" if end > start else str(start + 1))
        seen = [scores.get(i) for i in range(start, end + 1)]  # the tile is read once
        tile_max = seen[0]
        for s in seen:
            tile_max = max(tile_max, s)
        if start == 0:
            m = float(tile_max)
            running.set_text(row, RESCALE, "-")
        elif tile_max > m:
            factor = fmath.exp(m - tile_max)  # the old terms were relative to m, they must be relative to tile_max
            t.note(f"The maximum grows from {decimal(m)} to {tile_max}: everything summed so far is multiplied "
                   f"by exp({decimal(m)} - {tile_max}){size_of(factor)}")
            m = float(tile_max)
            total *= factor
            out[0] *= factor
            out[1] *= factor
            rescales += 1
            running.set_real(row, RESCALE, factor)
            running.mark(row, RESCALE, "active")
        else:
            running.set_text(row, RESCALE, "-")
        for k in range(len(seen)):
            weight = fmath.exp(seen[k] - m)  # never more than 1: the exponent is at most 0
            v1 = values.get(start + k, 0)
            v2 = values.get(start + k, 1)
            total += weight
            out[0] += weight * v1
            out[1] += weight * v2
        running.set_real(row, MAX, m)
        running.set_real(row, SUM, total)
        running.set_real(row, OUT1, out[0])
        running.set_real(row, OUT2, out[1])
    scores.range("tile", 1, 0)
    t.set("rescales", rescales)
    return m, total, out


def two_pass(scores: list[int], values: list[list[int]]) -> list[float]:
    """The ordinary computation, for checking: find the maximum, then sum exp(score - maximum) and the
    weighted values, then divide."""
    m = scores[0]
    for s in scores:
        m = max(m, s)
    total = 0.0
    out = [0.0, 0.0]
    for i in range(len(scores)):
        weight = fmath.exp(scores[i] - m)
        total += weight
        out[0] += weight * values[i][0]
        out[1] += weight * values[i][1]
    return [out[0] / total, out[1] / total]


def probabilities(scores: TracedArray, values: TracedGrid, m: float, total: float, column: int) -> list[float]:
    """The softmax itself, from the final m and l: this needs a second read of every score."""
    result = []
    for i in range(scores.size()):
        p = fmath.exp(scores.get(i) - m) / total
        values.set_real(i, column, p)
        result.append(p)
    return result


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Rescaled")
    raw_scores: list[int] = input["scores"]
    raw_values: list[list[int]] = input["values"]
    tile: int = input["tile"]
    n = len(raw_scores)
    scores = t.labelled_array("scores", raw_scores, [f"k{i + 1}" for i in range(n)])
    values = t.table("values", [f"k{i + 1}" for i in range(n)], ["v1", "v2", "weight"])
    for i in range(n):
        values.set(i, 0, raw_values[i][0])
        values.set(i, 1, raw_values[i][1])
    running = t.table("running", [], COLUMNS)
    t.set("tile size", tile)
    largest = raw_scores[0]
    for s in raw_scores:
        largest = max(largest, s)
    if largest > LARGEST_EXPONENT:
        digits = int(largest / fmath.log(10.0))
        t.note(f"A naive softmax would start with exp({largest}), about 10^{digits}: beyond the largest double "
               "(about 1.8 x 10^308). It overflows to infinity and infinity / infinity is not a number. "
               "Subtracting the maximum first keeps every exponent at or below 0")
    m, total, out = online_pass(scores, values, tile, running, t)
    result = [out[0] / total, out[1] / total]
    row = running.add_row("o / l")
    running.set_real(row, OUT1, result[0])
    running.set_real(row, OUT2, result[1])
    running.mark(row, OUT1, "done")
    running.mark(row, OUT2, "done")
    expected = two_pass(raw_scores, raw_values)
    gap = max(abs(result[0] - expected[0]), abs(result[1] - expected[1]))
    agreement = "equal to 12 decimal places" if gap < 1e-12 else "different"
    t.note(f"Attention output ({decimal(result[0])}, {decimal(result[1])}) after one pass; the two-pass "
           f"computation gives ({decimal(expected[0])}, {decimal(expected[1])}): {agreement}. "
           "The weights themselves need a second read of the scores")
    probabilities(scores, values, m, total, 2)
