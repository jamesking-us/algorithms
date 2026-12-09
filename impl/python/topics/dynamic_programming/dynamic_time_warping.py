"""Dynamic time warping: how alike two series are when either may run faster or slower in places."""

from algoviz import Tracer


def dynamic_time_warping(a: list[int], b: list[int], t: Tracer) -> list[tuple[int, int]]:
    """Match every sample of a with one or more samples of b, and the other way round, keeping both
    in order, so that the total of |a[i] - b[j]| over the matched pairs is as small as possible.
    Return the matched pairs (i, j) from first to last. Both series have at least one sample."""
    n, m = len(a), len(b)
    # Draw a above b: x is the time, y the value, and a is lifted clear of b.
    high = max(max(a), max(b))
    lift = high + 2
    series = t.plane("series", {"x_min": 0, "x_max": max(n, m, 2) - 1, "y_min": 0, "y_max": lift + high + 1,
                                "x_label": "time"})
    for i in range(n):
        series.add(float(i), float(a[i] + lift), "a" if i == 0 else None)
    series.path("a", [(float(i), float(a[i] + lift)) for i in range(n)])
    for j in range(m):
        series.add(float(j), float(b[j]), "b" if j == 0 else None)
    series.path("b", [(float(j), float(b[j])) for j in range(m)])

    # cost[i][j]: the cheapest warping of a[0..i] against b[0..j].
    cost = t.table("cost", [str(v) for v in a], [str(v) for v in b])
    for i in range(n):
        for j in range(m):
            apart = abs(a[i] - b[j])
            if i == 0 and j == 0:
                cost.set(i, j, apart)
            elif i == 0:
                left = cost.get(i, j - 1)  # b runs on while a waits at its first sample
                cost.set(i, j, apart + left)
            elif j == 0:
                above = cost.get(i - 1, j)
                cost.set(i, j, apart + above)
            else:
                diagonal = cost.get(i - 1, j - 1)  # both move on
                above = cost.get(i - 1, j)  # a moves on, b waits
                left = cost.get(i, j - 1)  # b moves on, a waits
                cost.set(i, j, apart + min(diagonal, above, left))
    t.set("distance", cost.value(n - 1, m - 1))

    # Walk back from the corner along the cheapest steps, and join each matched pair in the picture.
    pairs: list[tuple[int, int]] = []
    i, j = n - 1, m - 1
    while True:
        cost.mark(i, j, "path")
        series.path(f"a{i}-b{j}", [(float(i), float(a[i] + lift)), (float(j), float(b[j]))], state="path")
        pairs.append((i, j))
        if i == 0 and j == 0:
            break
        if i == 0:
            j -= 1
        elif j == 0:
            i -= 1
        else:
            diagonal = cost.value(i - 1, j - 1)
            above = cost.value(i - 1, j)
            left = cost.value(i, j - 1)
            if diagonal <= above and diagonal <= left:
                i -= 1
                j -= 1
            elif above <= left:
                i -= 1
            else:
                j -= 1
    pairs.reverse()
    return pairs


def run(input: dict, t: Tracer) -> None:
    dynamic_time_warping(input["a"], input["b"], t)
