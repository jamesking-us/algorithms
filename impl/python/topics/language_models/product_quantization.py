"""Product quantization: compress vectors for nearest-neighbour search. Each vector is cut into a few parts;
k-means over each part separately gives a small codebook of centroids, and a vector is stored as the number of
the nearest centroid in each part, a few small numbers in place of all its coordinates. To search, the squared
distance from the query's part to every centroid of that part goes in a lookup table once; the distance to any
stored vector is then the sum of one table entry per part (asymmetric distance: the query is not compressed).
The ranking this gives is compared with exact search.

The plane shows the first part only (its first two coordinates): its points coloured by code, its centroids and
the query. The other parts are trained the same way without being drawn."""

from algoviz import Prng, TracedGrid, TracedPlane, Tracer

LOW, HIGH = 0.0, 10.0  # the range the data is drawn from


def squared(a: list[float], b: list[float]) -> float:
    """The squared Euclidean distance between two vectors of the same length."""
    total = 0.0
    for k in range(len(a)):
        d = a[k] - b[k]
        total += d * d
    return total


def nearest(point: list[float], centroids: list[list[float]]) -> int:
    """The centroid closest to the point; the first of them if several are equally close."""
    best = 0
    best_distance = squared(point, centroids[0])
    for c in range(1, len(centroids)):
        distance = squared(point, centroids[c])
        if distance < best_distance:
            best, best_distance = c, distance
    return best


def ranked(distances: list[float]) -> list[int]:
    """Vector numbers from the nearest to the farthest; equal distances keep their order."""
    order: list[int] = []
    for i in range(len(distances)):
        k = len(order)
        while k > 0 and distances[order[k - 1]] > distances[i]:
            k -= 1
        order.insert(k, i)
    return order


def draw(prng: Prng, dims: int, clustered: bool, centres: list[list[float]], spread: float) -> list[float]:
    """One vector: around a randomly chosen centre, or anywhere in the range."""
    if clustered:
        centre = centres[prng.next_int(len(centres))]
        return [centre[k] + spread * prng.next_gaussian() for k in range(dims)]
    return [LOW + (HIGH - LOW) * prng.next_double() for _ in range(dims)]


def kmeans(points: list[list[float]], k: int, iterations: int, prng: Prng, plane: TracedPlane | None,
           t: Tracer) -> tuple[list[list[float]], list[int]]:
    """Lloyd's k-means, started from k distinct points chosen at random. With a plane, the points' groups and
    the centroids (drawn from point number len(points) on) are shown as they change."""
    starts: list[int] = []
    while len(starts) < k:
        i = prng.next_int(len(points))
        if i not in starts:
            starts.append(i)
    centroids = [list(points[i]) for i in starts]
    shown = []
    if plane is not None:
        for c in range(k):
            shown.append(plane.add(centroids[c][0], centroids[c][1], f"c{c}", "diamond"))
    codes = [-1] * len(points)
    for iteration in range(1, iterations + 1):
        changed = 0
        for i in range(len(points)):
            code = nearest(points[i], centroids)
            if code != codes[i]:
                codes[i] = code
                changed += 1
                if plane is not None:
                    plane.group(i, code)
        if plane is not None:
            t.set("iteration", iteration)
            t.set("codes changed", changed)
        if changed == 0:
            break
        for c in range(k):
            members = 0
            mean = [0.0] * len(centroids[c])
            for i in range(len(points)):
                if codes[i] == c:
                    members += 1
                    for d in range(len(mean)):
                        mean[d] += points[i][d]
            if members > 0:  # an empty cluster keeps its centroid
                centroids[c] = [x / members for x in mean]
                if plane is not None:
                    plane.move(shown[c], centroids[c][0], centroids[c][1])
    return centroids, codes


def overlap(query: list[float], vectors: list[list[float]], codebooks: list[list[list[float]]],
            codes: list[list[int]], top: int) -> int:
    """For one more query, untraced: how many of the true `top` nearest vectors the codes also rank in the top."""
    parts = len(codebooks)
    width = len(query) // parts
    approximate = [0.0] * len(vectors)
    exact = [0.0] * len(vectors)
    for i in range(len(vectors)):
        for m in range(parts):
            approximate[i] += squared(query[m * width:(m + 1) * width], codebooks[m][codes[m][i]])
        exact[i] = squared(vectors[i], query)
    truth = ranked(exact)[:top]
    found = 0
    for i in ranked(approximate)[:top]:
        if i in truth:
            found += 1
    return found


def decimal(value: float) -> str:
    """The number to two decimal places without trailing zeros, written the same way in every language."""
    hundredths = int(abs(value) * 100.0 + 0.5)
    text = str(hundredths // 100)
    if hundredths % 100 != 0:
        text += "." + str(hundredths % 100 // 10)
        if hundredths % 10 != 0:
            text += str(hundredths % 10)
    return "-" + text if value < 0.0 and hundredths > 0 else text


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Among the true nearest")
    t.legend("rejected", "Not among the true nearest")
    prng = Prng(input["seed"])
    count, dims, parts, k = input["count"], input["dims"], input["parts"], input["centroids"]
    width = dims // parts
    clustered = input["data"] == "clustered"
    centres = [[LOW + 1.0 + (HIGH - LOW - 2.0) * prng.next_double() for _ in range(dims)] for _ in range(input["clusters"])]
    vectors = [draw(prng, dims, clustered, centres, input["spread"]) for _ in range(count)]
    query = draw(prng, dims, clustered, centres, input["spread"])
    names = [f"v{i + 1}" for i in range(count)]
    plane = t.plane("part 1", input["plane"])
    for i in range(count):
        plane.add(vectors[i][0], vectors[i][1], names[i])
    q = plane.add(query[0], query[1], "q", "diamond")
    plane.mark(q, "target")
    # Train one codebook per part; only the first is drawn.
    codebooks: list[list[list[float]]] = []
    codes: list[list[int]] = []
    for m in range(parts):
        sub = [v[m * width:(m + 1) * width] for v in vectors]
        if m == 1:
            t.note(f"Part 1 has its {k} centroids. The other parts are trained the same way, without being drawn")
        centroids, part_codes = kmeans(sub, k, input["iterations"], prng, plane if m == 0 else None, t)
        codebooks.append(centroids)
        codes.append(part_codes)
    stored = t.table("codes", names, [f"part {m + 1}" for m in range(parts)] + ["PQ", "exact"])
    for i in range(count):
        for m in range(parts):
            stored.set(i, m, codes[m][i])
    t.note(f"Each vector of {dims} numbers is now stored as {parts} codes of 0 to {k - 1}")
    lookup = t.table("query to centroids", [f"part {m + 1}" for m in range(parts)], [f"c{c}" for c in range(k)])
    for m in range(parts):
        part = query[m * width:(m + 1) * width]
        for c in range(k):
            lookup.set_real(m, c, squared(part, codebooks[m][c]))
    approximate = [0.0] * count
    exact = [0.0] * count
    for i in range(count):
        for m in range(parts):
            approximate[i] += lookup.get_real(m, codes[m][i])
        stored.set_real(i, parts, approximate[i])
        exact[i] = squared(vectors[i], query)
        stored.set_real(i, parts + 1, exact[i])
    by_pq = ranked(approximate)
    by_exact = ranked(exact)
    top = input["top"]
    results = t.table("nearest", [str(r + 1) for r in range(top)], ["exact", "PQ"])
    found = 0
    for r in range(top):
        results.set_text(r, 0, names[by_exact[r]])
        results.set_text(r, 1, names[by_pq[r]])
        if by_pq[r] in by_exact[:top]:
            found += 1
            results.mark(r, 1, "target")
        else:
            results.mark(r, 1, "rejected")
    plane.mark(by_exact[0], "target")
    t.note(f"Of the {top} true nearest vectors, product quantization ranks {found} in its top {top}, "
           f"reading {parts} table entries per vector instead of {dims} coordinates")
    others = input["more_queries"]
    total = 0
    for _ in range(others):
        total += overlap(draw(prng, dims, clustered, centres, input["spread"]), vectors, codebooks, codes, top)
    t.note(f"Over {others} more queries drawn the same way, it ranks {decimal(total / others)} of the true {top} "
           f"in its top {top} on average")
