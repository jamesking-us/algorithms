"""Task graph and shared task list: tasks with durations and dependencies, and a pool of agents that
claim work from one shared list. A task goes on the list when everything it depends on is done; an
idle agent takes the task at the head of the list; the clock jumps to the next finish. A task whose
attempt fails goes back on the list. The agents are stand-ins: a task simply takes its duration."""

from algoviz import TracedGraph, TracedGrid, TracedQueue, Tracer

STATE, AGENT, START, END, TRIES = 0, 1, 2, 3, 4  # the columns of the board


def schedule(g: TracedGraph, board: TracedGrid, ready: TracedQueue, t: Tracer, durations: list[int], agents: int,
             failures: list[int]) -> tuple[int, list[int], list[int]]:
    """Run every task of the graph with `agents` agents. An edge u -> v says v depends on u; the graph
    has no cycle. failures[u] is how many attempts at task u fail before one succeeds. Return the
    finish time, and for every task the start of its successful attempt and its end."""
    n = g.size()
    waiting = [0] * n  # dependencies of each task that are not done yet
    for u, v, _ in g.edges():
        waiting[v] += 1
    left = list(failures)  # failures still to come
    tries = [0] * n
    start = [0] * n
    end = [0] * n
    holds = [-1] * agents  # the task each agent is working on, -1 if it is idle
    until = [0] * agents  # when that task's attempt ends
    time = 0
    t.set("time", time)
    for u in range(n):
        if waiting[u] == 0:
            post(g, board, ready, u)
        else:
            board.set_text(u, STATE, "wait")
    done = 0
    while done < n:
        # Every idle agent claims the task at the head of the shared list.
        for a in range(agents):
            if holds[a] < 0 and not ready.empty():
                u = ready.pop()
                holds[a] = u
                until[a] = time + durations[u]
                tries[u] += 1
                start[u] = time
                g.mark_node(u, "active")
                board.set_text(u, STATE, "run")
                board.mark(u, STATE, "active")
                board.set(u, AGENT, a + 1)
                board.set(u, START, time)
                board.set(u, TRIES, tries[u])
        # Nothing changes until an attempt ends: the clock jumps to the earliest end.
        time = -1
        for a in range(agents):
            if holds[a] >= 0 and (time < 0 or until[a] < time):
                time = until[a]
        t.set("time", time)
        for a in range(agents):
            if holds[a] < 0 or until[a] != time:
                continue
            u = holds[a]
            holds[a] = -1
            if left[u] > 0:  # the attempt failed: back on the list for whoever is free
                left[u] -= 1
                g.mark_node(u, "rejected")
                board.set_text(u, STATE, "fail")
                board.mark(u, STATE, "rejected")
                t.note(f"The attempt at {g.label(u)} fails at time {time}: the task goes back on the list")
                ready.push(u)
                continue
            done += 1
            end[u] = time
            g.mark_node(u, "done")
            board.set(u, END, time)
            board.set_text(u, STATE, "done")
            board.mark(u, STATE, "done")
            for v in g.neighbors(u):
                waiting[v] -= 1
                if waiting[v] == 0:  # its last dependency is done: no longer blocked
                    post(g, board, ready, v)
    return time, start, end


def post(g: TracedGraph, board: TracedGrid, ready: TracedQueue, u: int) -> None:
    """Put a task that nothing blocks any more on the shared list."""
    ready.push(u)
    g.mark_node(u, "frontier")
    board.set_text(u, STATE, "ready")
    board.mark(u, STATE, "frontier")


def finish_time(input: dict, agents: int) -> int:
    """The finish time with a pool of the given size, worked out without drawing anything."""
    quiet = Tracer.none()
    g = quiet.graph("tasks", input["graph"])
    board = quiet.table("board", [g.label(u) for u in range(g.size())], ["state", "agent", "start", "end", "tries"])
    return schedule(g, board, quiet.queue("task list"), quiet, input["durations"], agents, input["failures"])[0]


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Ready")
    t.legend("active", "Running")
    t.legend("done", "Done")
    t.legend("rejected", "Failed")
    t.legend("path", "This run")
    g = t.graph("tasks", input["graph"])
    n = g.size()
    board = t.table("board", [g.label(u) for u in range(n)], ["state", "agent", "start", "end", "tries"])
    ready = t.queue("task list", of="tasks")
    agents = input["agents"]
    schedule(g, board, ready, t, input["durations"], agents, input["failures"])
    # The same plan with pools of other sizes.
    pool = t.table("pool", ["1 agent", "2 agents", "3 agents", "no limit"], ["finish time"])
    for k in range(1, 4):
        pool.set(k - 1, 0, finish_time(input, k))
        if k == agents:
            pool.mark(k - 1, 0, "path")
    shortest = finish_time(input, n)  # an agent for every task: only the dependencies hold anything back
    pool.set(3, 0, shortest)
    t.note(f"With an agent for every task the plan still takes {shortest}: "
           "the chains of dependent tasks, not the size of the pool, set that floor")
