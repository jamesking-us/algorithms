"""Integer partitions: count the ways to write n as a sum with the p(n, k) table, then list them, largest parts first."""

from algoviz import TracedGrid, TracedStack, Tracer


def count_partitions(p: TracedGrid, n: int) -> int:
    """Fill p(m, k), the number of partitions of m into parts no larger than k, for k <= m <= n."""
    p.set(0, 0, 1)  # zero has one partition: the empty sum
    for m in range(1, n + 1):
        p.set(m, 0, 0)  # a positive number cannot be made from no parts
        for k in range(1, m + 1):
            # Either no part is as large as k, or one part is k and the rest is a partition of m - k.
            without = p.get(m, k - 1)
            rest = m - k
            with_k = p.get(rest, min(k, rest))
            p.set(m, k, without + with_k)
    p.mark(n, n, "path")
    return p.value(n, n)


def generate(p: TracedGrid, t: Tracer, parts: TracedStack, picked: list[int], rest: int, largest: int,
             found: list[list[int]]) -> None:
    """Every way to finish the partition in `picked`: parts summing to `rest`, none larger than `largest`."""
    t.enter("partitions", rest=rest, largest=largest)
    p.get(rest, largest)  # how many partitions this call will list
    if rest == 0:
        found.append(list(picked))
        t.set("partitions listed", len(found))
        t.set("latest", " + ".join(str(part) for part in picked))
    for part in range(largest, 0, -1):
        # Try the biggest next part first: that gives reverse lexicographic order.
        picked.append(part)
        parts.push(part)
        remaining = rest - part
        generate(p, t, parts, picked, remaining, min(part, remaining), found)
        picked.pop()
        parts.pop()
    t.exit()


def integer_partitions(t: Tracer, n: int) -> list[list[int]]:
    """Return every partition of n, each as its parts from largest to smallest, in reverse lexicographic order."""
    rows = [f"m={m}" for m in range(n + 1)]
    cols = [f"k={k}" for k in range(n + 1)]
    p = t.table("counts", rows, cols)  # counts[m][k] is p(m, k)
    t.legend("path", "p(n): the number of partitions")
    count_partitions(p, n)
    parts = t.stack("parts")
    found: list[list[int]] = []
    generate(p, t, parts, [], n, n, found)
    return found


def run(input: dict, t: Tracer) -> None:
    integer_partitions(t, input["n"])
