"""Work stealing: every worker has its own double-ended queue of tasks. A worker takes tasks from the
front of its own queue, and puts the subtasks a task spawns there too. A worker with nothing to do picks
another worker at random and steals the task at the back of that worker's queue. The same workload is
then run with no stealing and with one queue shared by all, to compare the finish times. The tasks are
stand-ins: each takes its given number of time units and may spawn further tasks when it ends."""

from algoviz import Prng, TracedGrid, Tracer


class Deque:
    """A worker's queue as a row of the table. Slot 0 is the back, where thieves take; the owner pushes
    and takes at the other end. Slots count from the right-hand side of the row, so the front of the
    queue is its left-most task."""

    def __init__(self, table: TracedGrid, row: int) -> None:
        self.table = table
        self.row = row
        self.tasks: list[int] = []  # back first
        self.back = 0  # the slot of tasks[0]
        self.widest = 0  # the most slots ever in use

    def empty(self) -> bool:
        return not self.tasks

    def column(self, slot: int) -> int:
        return self.table.cols() - 1 - slot

    def push_front(self, task: int) -> None:
        if not self.tasks:
            self.back = 0  # an empty queue starts again at the edge
        slot = self.back + len(self.tasks)
        self.tasks.append(task)
        self.widest = max(self.widest, slot + 1)
        self.table.set(self.row, self.column(slot), task + 1)

    def take_front(self) -> int:
        task = self.tasks.pop()
        self.table.clear(self.row, self.column(self.back + len(self.tasks)))
        return task

    def steal_back(self) -> int:
        self.table.get(self.row, self.column(self.back))  # the thief looks at the far end of the queue
        self.table.clear(self.row, self.column(self.back))
        self.back += 1
        return self.tasks.pop(0)


def simulate(queues: TracedGrid, timeline: TracedGrid, t: Tracer, durations: list[int], spawns: list[list[int]],
             start: list[list[int]], mode: str, prng: Prng) -> tuple[int, int, int]:
    """Run every task. `start` lists each worker's tasks, front first. mode is "steal", "none" (a worker
    with an empty queue stays idle) or "shared" (one queue for all, served in order). Time moves in
    units: in each, the idle workers look for work in turn, then every busy worker works one unit.
    Return the finish time, the number of steals, and the most slots any queue needed."""
    workers = len(start)
    deques = [Deque(queues, w) for w in range(workers)]
    shared: list[int] = []
    left = 0  # tasks not finished yet
    for w in range(workers):
        if mode == "shared":
            shared.extend(start[w])
        else:
            for task in reversed(start[w]):  # the first task of the list ends up at the front
                deques[w].push_front(task)
        left += len(start[w])
    running = [-1] * workers
    remaining = [0] * workers
    stolen = [False] * workers
    steals = 0
    misses = 0  # attempts to steal from a worker whose queue was empty
    time = 0
    while left > 0:
        t.set("time", time)
        for w in range(workers):
            if running[w] >= 0:
                continue
            task = -1
            stolen[w] = False
            if mode == "shared":
                if shared:
                    task = shared.pop(0)
            elif not deques[w].empty():
                task = deques[w].take_front()
            elif mode == "steal" and workers > 1:
                victim = prng.next_int(workers - 1)  # any worker but itself
                if victim >= w:
                    victim += 1
                if not deques[victim].empty():
                    task = deques[victim].steal_back()
                    stolen[w] = True
                    steals += 1
                    t.set("steals", steals)
                else:
                    misses += 1
                    t.set("failed steal attempts", misses)
            if task >= 0:
                running[w] = task
                remaining[w] = durations[task]
        for w in range(workers):
            task = running[w]
            if task < 0:
                continue
            timeline.set(w, time, task + 1)
            timeline.mark(w, time, "frontier" if stolen[w] else "done")
            remaining[w] -= 1
            if remaining[w] > 0:
                continue
            running[w] = -1
            left -= 1
            for child in spawns[task]:  # subtasks go to the front of the queue of the worker that made them
                left += 1
                if mode == "shared":
                    shared.append(child)
                else:
                    deques[w].push_front(child)
        time += 1
    widest = 0
    for deque in deques:
        widest = max(widest, deque.widest)
    return time, steals, widest


def dry_run(input: dict, mode: str) -> tuple[int, int, int]:
    """The same simulation with nothing drawn, in tables large enough for any run: a queue never holds
    more than every task, and some worker is busy in every time unit."""
    quiet = Tracer.none()
    durations = input["durations"]
    workers = [""] * len(input["queues"])
    return simulate(quiet.table("queues", workers, [""] * len(durations)),
                    quiet.table("timeline", workers, [""] * sum(durations)), quiet,
                    durations, input["spawns"], input["queues"], mode, Prng(input["seed"]))


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Own task")
    t.legend("frontier", "Stolen task")
    t.legend("path", "This run")
    workers = len(input["queues"])
    finish, _, widest = dry_run(input, "steal")  # how large the two tables must be
    queues = t.table("queues", [f"queue {w + 1}" for w in range(workers)], [""] * widest)
    timeline = t.table("timeline", [f"worker {w + 1}" for w in range(workers)], [str(s) for s in range(finish)])
    t.set("steals", 0)
    t.set("failed steal attempts", 0)
    finish, steals, _ = simulate(queues, timeline, t, input["durations"], input["spawns"], input["queues"], "steal",
                                 Prng(input["seed"]))
    compare = t.table("finish time", ["work stealing", "no stealing", "one shared queue"], ["time"])
    compare.set(0, 0, finish)
    compare.mark(0, 0, "path")
    alone, _, _ = dry_run(input, "none")
    compare.set(1, 0, alone)
    together, _, _ = dry_run(input, "shared")
    compare.set(2, 0, together)
    t.note(f"With {steals} {'steal' if steals == 1 else 'steals'} the work is done at time {finish}. Without "
           f"stealing it takes {alone}; one shared queue takes {together}, but every take from it is a point "
           "where the workers contend")
