"""Spinlocks and read-copy-update, with threads interleaved one shared-memory step at a time by a
scripted schedule.

- Test-and-set: a thread atomically sets a flag and looks at the old value; 0 means it got the lock.
  Whoever happens to try first after a release wins, so a thread can starve.
- Ticket lock: a thread takes the next number and waits until "now serving" reaches it: first come,
  first served.
- MCS lock: a thread appends its own node to a queue with one atomic swap of the tail and spins on a
  flag in its own node; the holder hands the lock on by clearing its successor's flag.
- Read-copy-update: readers take no lock at all. A writer copies the data, changes the copy, publishes
  it with one pointer store, and frees the old version only after every reader that might still be
  using it has finished (the grace period)."""

from algoviz import TracedNode, Tracer

DOING, ACQUIRED, SPINS, EXTRA = range(4)  # columns of the threads table
MAX_STEPS = 600  # the scheduler stops here whatever happens


class Thread:
    def __init__(self) -> None:
        self.phase = "start"
        self.done = 0  # acquisitions (or reads, or updates) finished
        self.spins = 0
        self.left = 0  # steps left in the critical section, or in the read
        self.ticket = 0
        self.node: TracedNode | None = None  # its MCS queue node, or the version a reader holds
        self.predecessor: TracedNode | None = None
        self.shown = ""


class Machine:
    """What every mechanism shares: the threads, their table, and the scheduler."""

    def __init__(self, input: dict, names: list[str], columns: list[str], t: Tracer) -> None:
        self.t = t
        self.rounds = input["rounds"]
        self.critical = input["critical"]
        self.names = names
        self.threads = [Thread() for _ in names]
        self.table = t.table("threads", names, columns)
        self.now = 0  # steps taken
        self.chart = None
        for i in range(len(names)):
            self.table.set(i, ACQUIRED, 0)
            self.table.set(i, SPINS, 0)

    def show(self, i: int, text: str, state: str) -> None:
        """Say what thread i is doing, if that has changed."""
        thread = self.threads[i]
        if thread.shown != text:
            thread.shown = text
            self.table.set_text(i, DOING, text)
            self.table.mark(i, DOING, state)

    def spin(self, i: int) -> None:
        thread = self.threads[i]
        thread.spins += 1
        self.table.set(i, SPINS, thread.spins)

    def enter(self, i: int) -> None:
        """Thread i is in its critical section."""
        thread = self.threads[i]
        thread.phase = "critical"
        thread.left = self.critical
        self.show(i, "holding", "path")

    def finish_round(self, i: int) -> None:
        thread = self.threads[i]
        thread.done += 1
        self.table.set(i, ACQUIRED, thread.done)
        if self.chart is not None:
            self.chart.add(self.names[i], self.now, thread.done)
        if thread.done == self.rounds:
            thread.phase = "finished"
            self.show(i, "done", "done")
        else:
            thread.phase = "start"
            self.show(i, "outside", "idle")

    def finished(self) -> bool:
        return all(thread.phase == "finished" for thread in self.threads)

    def step(self, i: int) -> None:
        raise NotImplementedError

    def simulate(self, schedule: str) -> None:
        """Run the scripted steps, then let the threads take turns until all are finished."""
        turn = 0
        while self.now < MAX_STEPS and not self.finished():
            if self.now < len(schedule):
                i = int(schedule[self.now])
            else:
                i = turn % len(self.threads)
                turn += 1
            self.now += 1
            if i < len(self.threads) and self.threads[i].phase != "finished":
                self.step(i)


class Lock(Machine):
    """A spinlock of one of three kinds, each thread taking it `rounds` times."""

    def __init__(self, input: dict, t: Tracer) -> None:
        names = [f"T{i}" for i in range(input["threads"])]
        self.kind = input["mechanism"]
        columns = ["doing", "acquired", "spins"] + (["ticket"] if self.kind == "ticket" else [])
        super().__init__(input, names, columns, t)
        self.chart = t.plot("times acquired", names, "step", "acquisitions", steps=names)
        for name in names:
            self.chart.add(name, 0, 0)
        self.flag = 0  # test-and-set: 1 while the lock is held
        self.next_ticket = 0
        self.serving = 0
        self.tail: TracedNode | None = None  # MCS: the last node in the queue
        if self.kind == "tas":
            t.set("lock", 0)
        elif self.kind == "ticket":
            t.set("next ticket", 0)
            t.set("now serving", 0)
        else:
            self.queue = t.nodes("queue", "list")

    def step(self, i: int) -> None:
        thread = self.threads[i]
        if thread.phase == "critical":
            thread.left -= 1
            if thread.left == 0:
                thread.phase = "release"
        elif thread.phase == "release" or thread.phase == "handing over":
            self.release(i)
        elif self.kind == "tas":
            self.test_and_set(i)
        elif self.kind == "ticket":
            self.ticket(i)
        else:
            self.mcs(i)

    def test_and_set(self, i: int) -> None:
        """One atomic test-and-set: write 1 into the flag and look at what was there."""
        old = self.flag
        self.flag = 1
        if old == 0:
            self.t.set("lock", 1)
            self.enter(i)
        else:
            self.spin(i)
            self.show(i, "waiting", "frontier")

    def ticket(self, i: int) -> None:
        thread = self.threads[i]
        if thread.phase == "start":  # one atomic fetch-and-add
            thread.ticket = self.next_ticket
            self.next_ticket += 1
            self.t.set("next ticket", self.next_ticket)
            self.table.set(i, EXTRA, thread.ticket)
            thread.phase = "waiting"
            self.show(i, "waiting", "frontier")
        elif self.serving == thread.ticket:
            self.enter(i)
        else:
            self.spin(i)

    def mcs(self, i: int) -> None:
        thread = self.threads[i]
        if thread.phase == "start":  # one atomic swap: the tail becomes this thread's node
            thread.node = self.queue.create(1, self.names[i])
            thread.predecessor = self.tail
            self.tail = thread.node
            self.queue.pointer("tail", self.tail)
            if thread.predecessor is None:
                thread.node.value = 0
                thread.node.mark("path")
                self.enter(i)
            else:
                thread.phase = "linking"
                self.show(i, "linking", "frontier")
        elif thread.phase == "linking":
            thread.predecessor.next = thread.node
            thread.phase = "waiting"
            self.show(i, "waiting", "frontier")
        elif thread.node.value == 0:  # a read of its own node only
            thread.node.mark("path")
            self.enter(i)
        else:
            self.spin(i)

    def release(self, i: int) -> None:
        thread = self.threads[i]
        if self.kind == "tas":
            self.flag = 0
            self.t.set("lock", 0)
        elif self.kind == "ticket":
            self.serving += 1
            self.t.set("now serving", self.serving)
        else:
            node = thread.node
            if node.next is None:
                if self.tail is node:  # compare-and-swap the tail from this node to nil: nobody is waiting
                    self.tail = None
                    self.queue.drop("tail")
                    self.queue.free(node)
                elif thread.phase == "release":  # someone has swapped the tail but not linked yet
                    thread.phase = "handing over"
                    self.show(i, "handoff", "frontier")
                    self.t.note(f"{self.names[i]} finds no successor linked, but the tail is no longer its node: "
                                f"a thread is between its swap and its link. {self.names[i]} must wait for it")
                    return
                else:
                    self.spin(i)
                    return
            else:
                node.next.value = 0  # hand the lock straight to the next thread in the queue
                self.queue.free(node)
            thread.node = None
        self.finish_round(i)


class Rcu(Machine):
    """One writer (thread 0) and some readers sharing a pointer to the current version of the data."""

    def __init__(self, input: dict, t: Tracer) -> None:
        names = ["writer"] + [f"reader {k}" for k in range(1, input["threads"])]
        super().__init__(input, names, ["doing", "finished", "spins", "sees"], t)
        self.grace = input["grace"]
        self.versions = t.nodes("versions", "list")
        self.made = 1
        self.current = self.versions.create(1, "v1")
        self.versions.pointer("current", self.current)
        self.old: TracedNode | None = None
        self.copy: TracedNode | None = None
        self.freed: list[int] = []  # the versions freed, by node number
        self.waiting_for: list[int] = []  # readers that may still hold the old version
        self.reading = [False] * len(names)
        self.explained = False  # the grace period has been explained once

    def label(self, node: TracedNode) -> str:
        return f"v{node.id + 1}"

    def step(self, i: int) -> None:
        if i == 0:
            self.write(i)
        else:
            self.read(i)

    def read(self, i: int) -> None:
        thread = self.threads[i]
        if thread.phase == "start":  # enter a read-side section and load the pointer: no lock, no write
            self.reading[i] = True
            thread.node = self.current
            self.versions.pointer(self.names[i], thread.node)
            self.table.set_text(i, EXTRA, self.label(thread.node))
            thread.phase = "reading"
            thread.left = self.critical
            self.show(i, "reading", "path")
        elif thread.phase == "reading":
            if thread.node.id in self.freed:
                if thread.shown != "unsafe":
                    self.t.note(f"The writer has freed {self.label(thread.node)}, which {self.names[i]} still holds: "
                                f"it reads memory that may already hold something else")
                self.show(i, "unsafe", "rejected")
            else:
                thread.node.value  # a read of the version it holds
            thread.left -= 1
            if thread.left == 0:
                thread.phase = "leaving"
        else:  # leave the read-side section
            self.reading[i] = False
            if i in self.waiting_for:
                self.waiting_for.remove(i)
                self.t.set("grace period", self.waited())
            self.versions.drop(self.names[i])
            self.table.clear(i, EXTRA)
            self.finish_round(i)

    def waited(self) -> str:
        if not self.waiting_for:
            return "over"
        return "waiting for " + ", ".join(self.names[i] for i in self.waiting_for)

    def write(self, i: int) -> None:
        thread = self.threads[i]
        if thread.phase == "start":  # copy the current version into new memory
            self.made += 1
            value = self.current.value
            self.copy = self.versions.create(value, f"v{self.made}")
            self.show(i, "copying", "frontier")
            thread.phase = "update"
        elif thread.phase == "update":  # change the private copy: no reader can see it yet
            self.copy.value = self.copy.peek() + 1
            self.show(i, "editing", "frontier")
            thread.phase = "publish"
        elif thread.phase == "publish":  # one pointer store makes the copy current
            self.old = self.current
            self.current = self.copy
            self.versions.pointer("current", self.current)
            self.waiting_for = [k for k in range(1, len(self.threads)) if self.reading[k]]
            if self.grace:
                if self.waiting_for and not self.explained:
                    self.t.note(f"{self.label(self.current)} is published: readers from now on see it. Readers already "
                                f"inside may hold {self.label(self.old)}, so it must stay until each of them has left")
                self.t.set("grace period", self.waited())
                thread.phase = "waiting"
                self.show(i, "waiting", "frontier")
            else:
                thread.phase = "free"
                self.show(i, "freeing", "rejected")
        elif thread.phase == "waiting":
            if self.waiting_for:
                self.spin(i)
            else:
                if not self.explained:
                    self.explained = True
                    self.t.note(f"Every reader that could have seen {self.label(self.old)} has left: the grace period "
                                f"is over and nobody can reach {self.label(self.old)} any more")
                thread.phase = "free"
                self.show(i, "freeing", "frontier")
        else:  # free the old version
            if self.waiting_for:
                self.t.note(f"The writer frees {self.label(self.old)} while "
                            f"{', '.join(self.names[k] for k in self.waiting_for)} may still be reading it")
            self.freed.append(self.old.id)
            self.versions.free(self.old)
            self.old = None
            self.t.set("grace period", None)
            self.finish_round(i)


def run(input: dict, t: Tracer) -> None:
    if input["mechanism"] == "rcu":
        t.legend("path", "Reading")
        t.legend("frontier", "Writing")
        t.legend("rejected", "Unsafe")
        t.legend("done", "Finished")
        machine: Machine = Rcu(input, t)
    else:
        t.legend("path", "Holds the lock")
        t.legend("frontier", "Waiting")
        t.legend("done", "Finished")
        machine = Lock(input, t)
    machine.simulate(input["schedule"])
    if machine.chart is not None:
        for i, name in enumerate(machine.names):
            machine.chart.add(name, machine.now, machine.threads[i].done)
    spins = ", ".join(f"{machine.names[i]} {machine.threads[i].spins}" for i in range(len(machine.threads)))
    t.note(f"Finished after {machine.now} steps. Steps spent spinning: {spins}")
