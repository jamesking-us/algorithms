"""Myers diff: the shortest edit script that turns sequence a into sequence b. In the edit graph a
step right deletes a character of a, a step down inserts a character of b, and a diagonal step
keeps a character the two share and costs nothing. For D = 0, 1, 2, ... the algorithm finds, on
every diagonal, the furthest point reachable with D edits, until one of them is the far corner;
then it walks back through the saved rounds to list the edits."""

from algoviz import TracedGrid, Tracer


def shortest_edit(a: str, b: str, graph: TracedGrid, furthest: TracedGrid, t: Tracer) -> list[list[int]]:
    """Explore until the corner is reached. Return, for every D tried, the furthest x on each
    diagonal after that round: entry k + offset is diagonal k, where k = x - y."""
    n = len(a)
    m = len(b)
    offset = n + m + 1
    v = [0] * (2 * offset + 1)  # v[k + offset]: the furthest x reached on diagonal k
    history: list[list[int]] = []
    for d in range(n + m + 1):
        t.set("edits", d)
        for k in range(-d, d + 1, 2):
            # Reach diagonal k from a neighbour with one edit: down from k + 1 or right from k - 1,
            # whichever gets further.
            if k == -d or (k != d and v[k - 1 + offset] < v[k + 1 + offset]):
                x = v[k + 1 + offset]  # down: insert b[y - 1]
            else:
                x = v[k - 1 + offset] + 1  # right: delete a[x - 1]
            y = x - k
            inside = x <= n and y <= m  # the loop also visits points past the edges, which are not drawn
            if inside:
                graph.set(y, x, d)
            while x < n and y < m and a[x] == b[y]:
                x += 1  # a snake: matching characters cost nothing
                y += 1
                graph.set(y, x, d)
                graph.mark(y, x, "visited")
            v[k + offset] = x
            if -m <= k <= n:
                furthest.set(0, k + m, x)
            if x >= n and y >= m:
                history.append(list(v))
                return history
        history.append(list(v))
    return history


def walk_back(a: str, b: str, history: list[list[int]], graph: TracedGrid) -> list[tuple[str, str]]:
    """Follow the saved rounds from the corner back to the start. Return the edit script in order:
    ("keep", c), ("delete", c) or ("insert", c) for each character."""
    n = len(a)
    m = len(b)
    offset = n + m + 1
    script: list[tuple[str, str]] = []
    x = n
    y = m
    for d in range(len(history) - 1, 0, -1):
        v = history[d - 1]
        k = x - y
        if k == -d or (k != d and v[k - 1 + offset] < v[k + 1 + offset]):
            previous_k = k + 1
        else:
            previous_k = k - 1
        previous_x = v[previous_k + offset]
        previous_y = previous_x - previous_k
        while x > previous_x and y > previous_y:
            graph.mark(y, x, "path")
            x -= 1
            y -= 1
            script.append(("keep", a[x]))
        graph.mark(y, x, "path")
        if x == previous_x:
            script.append(("insert", b[previous_y]))
        else:
            script.append(("delete", a[previous_x]))
        x = previous_x
        y = previous_y
    while x > 0:  # the snake of round 0 runs back to the start
        graph.mark(y, x, "path")
        x -= 1
        y -= 1
        script.append(("keep", a[x]))
    graph.mark(0, 0, "path")
    script.reverse()
    return script


def diff(a: str, b: str, t: Tracer) -> list[tuple[str, str]]:
    """The shortest edit script from a to b."""
    graph = t.table("edit graph", [""] + list(b), [""] + list(a))
    furthest = t.table("furthest x", ["x"], [str(k) for k in range(-len(b), len(a) + 1)])
    out = t.text("diff", "")
    history = shortest_edit(a, b, graph, furthest, t)
    script = walk_back(a, b, history, graph)
    for action, c in script:
        at = out.size()
        if action == "keep":
            out.append(" " + c)
        elif action == "delete":
            out.append("-" + c)
            out.mark(at, "rejected")
            out.mark(at + 1, "rejected")
        else:
            out.append("+" + c)
            out.mark(at, "done")
            out.mark(at + 1, "done")
    return script


def run(input: dict, t: Tracer) -> None:
    t.legend("visited", "Snake")
    t.legend("path", "Shortest edit path")
    t.legend("rejected", "Deleted")
    t.legend("done", "Inserted")
    diff(input["a"], input["b"], t)
