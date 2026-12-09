"""Critical path method: earliest and latest start of every task in a project, and the chain of tasks that cannot slip."""

from algoviz import TracedGraph, TracedGrid, Tracer

DURATION, EARLY_START, EARLY_FINISH, LATE_START, LATE_FINISH, SLACK = 0, 1, 2, 3, 4, 5  # the rows of the table


def topological_order(g: TracedGraph, t: Tracer) -> list[int]:
    """Kahn's algorithm, untraced except for the order it produces."""
    indegree = [0] * g.size()
    successors: list[list[int]] = [[] for _ in range(g.size())]
    for u, v, _ in g.edges():
        indegree[v] += 1
        successors[u].append(v)
    order = t.list("order", of="g")
    ready = [u for u in range(g.size()) if indegree[u] == 0]
    while ready:
        u = ready.pop(0)
        order.append(u)
        for v in successors[u]:
            indegree[v] -= 1
            if indegree[v] == 0:
                ready.append(v)
    return order.to_list()


def critical_path(g: TracedGraph, schedule: TracedGrid, t: Tracer, duration: list[int]) -> tuple[int, list[int]]:
    """Return the length of the project and the slack of every task.

    Node u is a task that takes duration[u]; an edge u -> v says that v cannot start before u finishes.
    The graph must have no cycle.
    """
    n = g.size()
    for u in range(n):
        schedule.set(DURATION, u, duration[u])
        g.set_value(u, 0)
    order = topological_order(g, t)

    # Forward pass: a task can start once the last of the tasks before it has finished.
    early_start = [0] * n
    early_finish = [0] * n
    for u in order:
        g.mark_node(u, "active")
        schedule.set(EARLY_START, u, early_start[u])
        early_finish[u] = early_start[u] + duration[u]
        schedule.set(EARLY_FINISH, u, early_finish[u])
        for v in g.neighbors(u):
            if early_finish[u] > early_start[v]:
                early_start[v] = early_finish[u]
                g.set_value(v, early_start[v])
        g.mark_node(u, "visited")
    length = 0
    for u in range(n):
        length = max(length, early_finish[u])
    t.set("project length", length)

    # Backward pass: a task must finish before the first of the tasks after it has to start.
    t.note("Backward pass, from the end: the latest each task may finish without delaying the project")
    for u in range(n):
        g.set_value(u, None)
    late_start = [0] * n
    late_finish = [length] * n
    slack = [0] * n
    for u in reversed(order):
        g.mark_node(u, "active")
        for v in g.neighbors(u):
            if late_start[v] < late_finish[u]:
                late_finish[u] = late_start[v]
        schedule.set(LATE_FINISH, u, late_finish[u])
        late_start[u] = late_finish[u] - duration[u]
        schedule.set(LATE_START, u, late_start[u])
        slack[u] = late_start[u] - early_start[u]
        schedule.set(SLACK, u, slack[u])
        g.set_value(u, slack[u])
        g.mark_node(u, "path" if slack[u] == 0 else "done")

    # A dependency is critical when it joins two critical tasks with no gap between them.
    for u, v, _ in g.edges():
        if slack[u] == 0 and slack[v] == 0 and early_finish[u] == early_start[v]:
            g.mark_edge(u, v, "path")
    return length, slack


def run(input: dict, t: Tracer) -> None:
    t.legend("path", "Critical")
    t.legend("done", "Has slack")
    g = t.graph("g", input["graph"])
    labels = [g.label(u) for u in range(g.size())]
    schedule = t.table(
        "schedule", ["duration", "earliest start", "earliest finish", "latest start", "latest finish", "slack"], labels
    )
    critical_path(g, schedule, t, input["durations"])
