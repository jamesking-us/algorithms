"""Contract-net task allocation: a manager announces each task to every worker agent, the workers that
can do it bid the time at which they would finish it, and the manager awards the task to the earliest
bid. A worker that already holds as many tasks as it will take declines. The schedule is then compared
with two allocations that use no bids: dealing the tasks round robin, and dealing them round robin
while idle workers steal queued tasks from busy ones.

No language model runs here: each worker's estimate is a scripted cost per unit of work, which may
differ from what the work really costs it."""

from algoviz import TracedGraph, TracedGrid, Tracer

MANAGER = 0  # node 0 of the graph; worker w is node w + 1


class Worker:
    def __init__(self, name: str, cost: list[int], claims: list[int]) -> None:
        self.name = name
        self.cost = cost  # ticks per unit of each kind of task; 0 means it lacks the skill
        self.claims = claims  # what it believes those costs are, and bids with

    def can(self, kind: int) -> bool:
        return self.cost[kind] > 0


def promised_finish(worker: Worker, tasks: list[tuple[int, int]], queue: list[int]) -> int:
    """When a worker believes it will finish its queue."""
    return sum(tasks[i][1] * worker.claims[tasks[i][0]] for i in queue)


def round_robin(workers: list[Worker], tasks: list[tuple[int, int]]) -> list[list[int]]:
    """Deal the tasks in turn to the next worker that has the skill. Return each worker's queue."""
    queues: list[list[int]] = [[] for _ in workers]
    turn = 0
    for i, (kind, _) in enumerate(tasks):
        while not workers[turn % len(workers)].can(kind):
            turn += 1
        queues[turn % len(workers)].append(i)
        turn += 1
    return queues


def finish_times(workers: list[Worker], tasks: list[tuple[int, int]], queues: list[list[int]]) -> list[int]:
    """When each worker finishes its queue, at its real costs."""
    return [sum(tasks[i][1] * workers[w].cost[tasks[i][0]] for i in queues[w]) for w in range(len(workers))]


def work_stealing(workers: list[Worker], tasks: list[tuple[int, int]]) -> int:
    """Deal round robin, then let a worker whose queue is empty take the last task from the longest
    queue it has the skill for. Return when the last task finishes."""
    queues = round_robin(workers, tasks)
    free_at = [0] * len(workers)
    retired = [False] * len(workers)
    while not all(retired):
        w = min((v for v in range(len(workers)) if not retired[v]), key=lambda v: (free_at[v], v))
        if queues[w]:
            task = queues[w].pop(0)
        else:
            victim = -1
            for v in range(len(workers)):
                if queues[v] and workers[w].can(tasks[queues[v][-1]][0]) \
                        and (victim < 0 or len(queues[v]) > len(queues[victim])):
                    victim = v
            if victim < 0:
                retired[w] = True  # nothing left that it can do
                continue
            task = queues[victim].pop()
        free_at[w] += tasks[task][1] * workers[w].cost[tasks[task][0]]
    return max(free_at)


def contract_net(g: TracedGraph, bids: TracedGrid, workers: list[Worker], tasks: list[tuple[int, int]],
                 names: list[str], capacity: int, t: Tracer) -> tuple[list[list[int]], int]:
    """Announce every task in order and award it to the earliest bid. Return each worker's tasks and
    the number of messages sent."""
    queues: list[list[int]] = [[] for _ in workers]
    promised = [0] * len(workers)  # when each worker believes it will be done with what it has won
    messages = 0
    for i, (kind, size) in enumerate(tasks):
        t.set("announced", names[i])
        g.mark_node(MANAGER, "active")
        messages += len(workers)
        best = -1
        best_bid = 0
        for w, worker in enumerate(workers):
            if not worker.can(kind):
                bids.set_text(i, w, "-")
                continue
            if len(queues[w]) >= capacity:
                bids.set_text(i, w, "busy")
                g.label_edge(MANAGER, w + 1, "busy")
                messages += 1
                continue
            bid = promised[w] + size * worker.claims[kind]
            bids.set(i, w, bid)
            g.label_edge(MANAGER, w + 1, f"bid {bid}")
            messages += 1
            if best < 0 or bid < best_bid:
                best, best_bid = w, bid
        if best < 0:  # every worker that could do it is full: give it to the one that will be free first
            for w, worker in enumerate(workers):
                if worker.can(kind) and (best < 0 or promised[w] < promised[best]):
                    best = w
            best_bid = promised[best] + size * workers[best].claims[kind]
            t.note(f"Every worker that can do {names[i]} is busy: the manager waits for {workers[best].name}, "
                   "the first to free up")
            bids.set(i, best, best_bid)
        bids.mark(i, best, "done")
        g.label_edge(MANAGER, best + 1, f"award {names[i]}")
        messages += 1
        queues[best].append(i)
        promised[best] = best_bid
        g.set_value(best + 1, best_bid)
        t.set("messages", messages)
    g.mark_node(MANAGER, "done")
    return queues, messages


def allocate(g: TracedGraph, workers: list[Worker], tasks: list[tuple[int, int]], names: list[str], capacity: int,
             t: Tracer) -> list[int]:
    """Run the contract net, then compare it with round robin and work stealing. Return the three
    finishing times of the last task, in that order."""
    bids = t.table("bids", names, [w.name for w in workers])
    queues, messages = contract_net(g, bids, workers, tasks, names, capacity, t)
    actual = finish_times(workers, tasks, queues)
    for w in range(len(workers)):
        g.set_value(w + 1, actual[w])
        promised = promised_finish(workers[w], tasks, queues[w])
        if actual[w] > promised:
            g.mark_node(w + 1, "rejected")
            t.note(f"{workers[w].name} promised to finish at {promised} but takes until {actual[w]}: its estimates "
                   "were too low")
    makespans = [max(actual), max(finish_times(workers, tasks, round_robin(workers, tasks))), work_stealing(workers, tasks)]
    chart = t.labelled_array("last task done", makespans, ["contract net", "round robin", "work stealing"])
    best = min(makespans)
    for k in range(3):
        if makespans[k] == best:
            chart.mark(k, "done")
    t.note(f"Last task done at tick {makespans[0]} with the contract net, {makespans[1]} round robin, "
           f"{makespans[2]} with work stealing. The contract net sent {messages} messages; dealing sends "
           f"{len(tasks)}")
    return makespans


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Announcing")
    t.legend("done", "Awarded")
    t.legend("rejected", "Late")
    kinds = input["kinds"]
    workers = []
    for spec in input["workers"]:
        workers.append(Worker(spec["name"], spec["cost"], spec.get("claims", spec["cost"])))
    tasks = [(kinds.index(task["kind"]), task["size"]) for task in input["tasks"]]
    names = [f'{task["name"]} {task["kind"]} {task["size"]}' for task in input["tasks"]]
    g = t.graph("agents", input["graph"])
    allocate(g, workers, tasks, names, input["capacity"], t)
