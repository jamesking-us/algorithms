"""Test impact selection: after a change, run only the tests that the change can affect. The build
knows which file imports which. From the changed file, follow those edges to everything that imports it,
directly or through other files; the tests reached that way are selected and the rest are skipped. The
answer is only as good as the graph: an import made while the program runs is on no list, and a test
that depends on it is skipped although the change can break it."""

from algoviz import TracedGraph, TracedQueue, Tracer


def users_of(files: int, edges: list[tuple[int, int]]) -> list[list[int]]:
    """For each file, the files that import it. An edge (u, v) says that v imports u."""
    users: list[list[int]] = [[] for _ in range(files)]
    for u, v in edges:
        users[u].append(v)
    return users


def reached_from(changed: int, users: list[list[int]]) -> list[bool]:
    """Every file a change to `changed` can affect: the file itself and whatever imports it, through
    any number of files."""
    reached = [False] * len(users)
    reached[changed] = True
    waiting = [changed]
    while waiting:
        u = waiting.pop()
        for v in users[u]:
            if not reached[v]:
                reached[v] = True
                waiting.append(v)
    return reached


def select(g: TracedGraph, users: list[list[int]], changed: int, is_test: list[bool],
           worklist: TracedQueue) -> list[bool]:
    """The same walk over the edges the build has recorded, breadth first and shown: return which
    files the change can affect as far as the build knows."""
    reached = [False] * g.size()
    reached[changed] = True
    g.mark_node(changed, "pivot")
    worklist.push(changed)
    while not worklist.empty():
        u = worklist.pop()
        for v in users[u]:
            g.inspect(u, v)
            if reached[v]:
                continue
            reached[v] = True
            g.mark_edge(u, v, "visited")
            g.mark_node(v, "path" if is_test[v] else "visited")
            worklist.push(v)
    return reached


def run(input: dict, t: Tracer) -> None:
    t.legend("pivot", "Changed")
    t.legend("visited", "Can be affected")
    t.legend("path", "Test selected")
    t.legend("done", "Test skipped")
    t.legend("rejected", "Imported at run time: not in the build's graph")
    t.legend("target", "Skipped, but the change reaches it")
    g = t.graph("files", input["graph"])
    files = g.size()
    changed = input["changed"]
    tests = input["tests"]
    seconds = input["seconds"]
    is_test = [False] * files
    for k in range(len(tests)):
        is_test[tests[k]] = True
        g.set_value(tests[k], seconds[k])
    unrecorded = [(edge[0], edge[1]) for edge in input["unrecorded"]]
    for u, v in unrecorded:
        g.mark_edge(u, v, "rejected")
        g.label_edge(u, v, "at run time")
    every_edge = [(u, v) for u, v, _ in g.edges()]
    recorded = [edge for edge in every_edge if edge not in unrecorded]

    reached = select(g, users_of(files, recorded), changed, is_test, t.queue("worklist", of="files"))
    selected = 0
    cost = 0
    total = 0
    for k in range(len(tests)):
        total += seconds[k]
        if reached[tests[k]]:
            selected += 1
            cost += seconds[k]
        else:
            g.mark_node(tests[k], "done")
    t.set("tests selected", f"{selected} of {len(tests)}")
    t.set("seconds to run", f"{cost} of {total}")

    really = reached_from(changed, users_of(files, every_edge))  # what the change can affect in fact
    missed = [test for test in tests if really[test] and not reached[test]]
    name = g.label(changed)
    if missed:
        for u, v in unrecorded:
            if really[u]:
                g.mark_edge(u, v, "target")
        for test in missed:
            g.mark_node(test, "target")
        names = ", ".join(g.label(test) for test in missed)
        t.note(f"The graph selects {selected} of {len(tests)} tests, {cost} of {total} seconds. But {name} also "
               f"reaches {names}, through an import made at run time that the graph does not have. That was "
               "skipped, and if the change breaks it nobody is told")
    elif selected == 0:
        t.note(f"No test reaches {name}, so nothing is selected. That is a hole in the tests, not a sign that "
               "the change is safe")
    elif selected == len(tests):
        t.note(f"Every test imports {name}, directly or through other files: all {len(tests)} are selected and "
               "nothing is saved")
    else:
        t.note(f"{selected} of {len(tests)} tests can be affected by the change to {name}. Running only those "
               f"takes {cost} of {total} seconds")
