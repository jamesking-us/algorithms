"""Lock-free queue (Michael and Scott): a linked list with a dummy node at the front, changed only
by compare-and-swap. A thread reads the shared pointers into locals, decides what the next state
should be, and installs it with one compare-and-swap that succeeds only if the pointer still has
the value the thread read; otherwise it reads again. An enqueue takes two steps (link the node,
then move the tail), so any thread that finds the tail lagging moves it forward itself.

The same file runs a lock-free stack with a free list, to show the ABA problem: a compare-and-swap
cannot tell "unchanged" from "changed and changed back", unless a version counter is compared too.

The threads are interleaved one shared-memory step at a time by a scripted schedule.
"""

from algoviz import TracedNode, Tracer

OP = 0  # the first column of the threads table: what the thread is doing
HEAD, TAIL, NEXT, CAS_NEXT, CAS_TAIL, CAS_HEAD = range(1, 7)  # the queue's steps, and their columns
QUEUE_COLUMNS = ["op", "head", "tail", "next", "CAS next", "CAS tail", "CAS head"]
TOP, AFTER, CAS_TOP, VERSION = range(1, 5)  # the stack's steps, and their columns
STACK_COLUMNS = ["op", "top", "next", "CAS top", "version"]
MAX_STEPS = 400  # the scheduler stops here whatever happens


class Thread:
    """One thread: its list of operations, where it is in the current one, and its local variables."""

    def __init__(self, ops: list[list]) -> None:
        self.ops = ops
        self.at = 0  # the operation it is on
        self.pc = -1  # the column of its next step; -1 between operations
        self.node: TracedNode | None = None  # the node it is adding
        self.first: TracedNode | None = None  # its snapshot of head (queue) or top (stack)
        self.tail: TracedNode | None = None
        self.next: TracedNode | None = None
        self.version = 0
        self.linked = False  # an enqueue has linked its node and only has the tail left to move
        self.stale = False  # a compare-and-swap failed: the snapshot is to be thrown away and read again
        self.failed_at = -1  # the column of that compare-and-swap
        self.shown: list[int] = []  # the columns of its row that hold a snapshot or a result

    def finished(self) -> bool:
        return self.at == len(self.ops)


class Machine:
    """What the queue and the stack share: the threads, their table, and the scheduler."""

    def __init__(self, columns: list[str], threads: list[list[list]], t: Tracer) -> None:
        self.t = t
        self.threads = [Thread(ops) for ops in threads]
        self.table = t.table("threads", [f"T{i}" for i in range(len(threads))], columns)
        self.label: list[str] = []  # by node number
        self.results: list[int] = []
        self.failed = 0  # compare-and-swaps that failed
        self.running = -1

    def name(self, node: TracedNode | None) -> str:
        return "nil" if node is None else self.label[node.id]

    def show(self, i: int, column: int, text: str) -> None:
        """Write a snapshot or a result into thread i's row."""
        self.table.set_text(i, column, text)
        self.threads[i].shown.append(column)

    def goto(self, i: int, column: int) -> None:
        """Move thread i to its next step. A failed compare-and-swap stays marked until the row is wiped."""
        thread = self.threads[i]
        if thread.pc >= 0:
            self.table.mark(i, thread.pc, "target" if thread.pc == thread.failed_at else "idle")
        thread.pc = column
        if column >= 0:
            self.table.mark(i, column, "active")

    def wipe(self, i: int) -> None:
        """Forget thread i's snapshot: it is about to read everything again."""
        thread = self.threads[i]
        for column in thread.shown:
            self.table.clear(i, column)
        if thread.failed_at >= 0:
            self.table.mark(i, thread.failed_at, "active" if thread.failed_at == thread.pc else "idle")
        thread.shown = []
        thread.failed_at = -1
        thread.stale = False

    def fail(self, i: int, column: int, why: str) -> None:
        self.show(i, column, "fail")
        self.threads[i].failed_at = column
        self.failed += 1
        self.t.set("failed compare-and-swaps", self.failed)
        self.t.note(f"T{i}: {why}")

    def retry(self, i: int, column: int) -> None:
        """Send thread i back to its first step. Its row keeps the failed attempt until it runs again."""
        self.threads[i].stale = True
        self.goto(i, column)

    def finish(self, i: int) -> None:
        thread = self.threads[i]
        thread.at += 1
        self.goto(i, -1)
        if thread.finished():
            self.table.mark(i, OP, "done")

    def begin(self, i: int) -> None:
        raise NotImplementedError

    def step(self, i: int) -> None:
        raise NotImplementedError

    def simulate(self, schedule: str) -> None:
        """Run the scripted steps, then let the threads take turns until every operation is done."""
        steps = 0
        turn = 0
        while steps < MAX_STEPS and not all(thread.finished() for thread in self.threads):
            if steps < len(schedule):
                i = int(schedule[steps])
            else:
                i = turn % len(self.threads)
                turn += 1
            steps += 1
            if i >= len(self.threads) or self.threads[i].finished():
                continue
            if i != self.running:
                self.running = i
                self.t.set("running", f"T{i}")
            if self.threads[i].pc < 0:
                self.wipe(i)
                self.begin(i)
            elif self.threads[i].stale:
                self.wipe(i)
            self.step(i)


class MichaelScottQueue(Machine):
    def __init__(self, initial: list[int], threads: list[list[list]], t: Tracer) -> None:
        super().__init__(QUEUE_COLUMNS, threads, t)
        self.nodes = t.nodes("queue", "list")
        self.taken = t.list("dequeued")
        self.head = self.create(0, "D")  # the dummy node: the first value is in the node after head
        self.head.mark("visited")
        self.tail = self.head
        for value in initial:
            node = self.create(value, str(value))
            self.tail.next = node
            self.tail = node
        self.nodes.pointer("head", self.head)
        self.nodes.pointer("tail", self.tail)

    def create(self, value: int, label: str) -> TracedNode:
        node = self.nodes.create(value, label)
        self.label.append(label)
        return node

    def begin(self, i: int) -> None:
        thread = self.threads[i]
        op = thread.ops[thread.at]
        self.table.set_text(i, OP, op[0])
        thread.linked = False
        if op[0] == "enq":
            thread.node = self.create(op[1], str(op[1]))  # private until it is linked
            self.goto(i, TAIL)
        else:
            self.goto(i, HEAD)

    def step(self, i: int) -> None:
        """Thread i takes its next step: one read or one compare-and-swap of shared memory."""
        thread = self.threads[i]
        enqueue = thread.ops[thread.at][0] == "enq"
        if thread.pc == HEAD:
            thread.first = self.head
            self.show(i, HEAD, self.name(thread.first))
            self.goto(i, TAIL)
        elif thread.pc == TAIL:
            thread.tail = self.tail
            self.show(i, TAIL, self.name(thread.tail))
            self.goto(i, NEXT)
        elif thread.pc == NEXT:
            thread.next = thread.tail.next if enqueue else thread.first.next
            self.show(i, NEXT, self.name(thread.next))
            if enqueue:
                if thread.next is None:
                    self.goto(i, CAS_NEXT)
                else:
                    self.t.note(f"T{i}: a node already follows the tail it read, so the tail is lagging. Help it forward first")
                    self.goto(i, CAS_TAIL)
            elif thread.first is not thread.tail:
                self.goto(i, CAS_HEAD)
            elif thread.next is None:
                self.t.note(f"T{i}: head and tail are the same node and nothing follows it: the queue is empty")
                self.finish(i)
            else:
                self.t.note(f"T{i}: head and tail are the same node, yet a node follows it: the tail is lagging. Help it forward first")
                self.goto(i, CAS_TAIL)
        elif thread.pc == CAS_NEXT:  # link the new node after the tail this thread read, if nothing follows it yet
            if thread.tail.next is None:
                thread.tail.next = thread.node
                self.show(i, CAS_NEXT, "ok")
                thread.linked = True
                self.goto(i, CAS_TAIL)
            else:
                self.fail(i, CAS_NEXT, f"{self.name(thread.tail)}.next is no longer nil: another thread linked its node first. Read again")
                self.retry(i, TAIL)
        elif thread.pc == CAS_TAIL:  # move the shared tail on, if it is still the node this thread read
            target = thread.node if thread.linked else thread.next
            if self.tail is thread.tail:
                self.tail = target
                self.nodes.pointer("tail", target)
                self.show(i, CAS_TAIL, "ok")
            elif thread.linked:
                self.fail(i, CAS_TAIL, "the tail has moved already: another thread helped. Nothing is left to do")
            else:
                self.fail(i, CAS_TAIL, "the tail has moved already. Read again")
            if thread.linked:
                self.finish(i)
            else:
                self.retry(i, TAIL if enqueue else HEAD)
        else:  # CAS_HEAD: move the shared head on, if it is still the node this thread read
            if self.head is thread.first:
                old = self.head
                self.head = thread.next
                self.nodes.pointer("head", self.head)
                value = self.head.value
                self.head.mark("visited")  # the node whose value was taken is the new dummy
                self.nodes.free(old)
                self.taken.append(value)
                self.results.append(value)
                self.show(i, CAS_HEAD, "ok")
                self.finish(i)
            else:
                self.fail(i, CAS_HEAD, "the head has moved: another thread took that value. Read again")
                self.retry(i, HEAD)

    def contents(self) -> list[int]:
        """The values in the queue, front first, untraced."""
        values = []
        node = self.head.next
        while node is not None:
            values.append(node.peek())
            node = node.next
        return values


class TreiberStack(Machine):
    """A lock-free stack whose popped nodes go to a free list and are handed out again, oldest first."""

    def __init__(self, initial: list[int], threads: list[list[list]], versioned: bool, t: Tracer) -> None:
        super().__init__(STACK_COLUMNS if versioned else STACK_COLUMNS[:4], threads, t)
        self.versioned = versioned
        self.nodes = t.nodes("stack", "list")
        self.taken = t.list("popped")
        self.value: list[int] = []  # by node number
        self.free: list[TracedNode] = []
        self.top: TracedNode | None = None
        self.changes = 0  # successful compare-and-swaps of top: the version counter, when one is used
        below: TracedNode | None = None
        for value in initial:  # the top of the stack comes first
            node = self.allocate(value)
            if below is None:
                self.top = node
            else:
                below.next = node
            below = node
        self.nodes.pointer("top", self.top)
        if versioned:
            t.set("version", 0)

    def allocate(self, value: int) -> TracedNode:
        """A node for the value: the one freed longest ago, or a new one if none is free."""
        if self.free:
            node = self.free.pop(0)
            node.mark("idle")
            self.value[node.id] = value
        else:
            label = chr(ord("A") + len(self.label))
            node = self.nodes.create(value, label)
            self.label.append(label)
            self.value.append(value)
        node.note(str(value))
        return node

    def begin(self, i: int) -> None:
        thread = self.threads[i]
        self.table.set_text(i, OP, thread.ops[thread.at][0])
        thread.node = None
        self.goto(i, TOP)

    def step(self, i: int) -> None:
        """Thread i takes its next step: one read or one compare-and-swap of shared memory."""
        thread = self.threads[i]
        op = thread.ops[thread.at]
        if thread.pc == TOP:
            if op[0] == "push" and thread.node is None:
                thread.node = self.allocate(op[1])
            thread.first = self.top
            thread.version = self.changes
            self.show(i, TOP, self.name(thread.first))
            if self.versioned:
                self.show(i, VERSION, str(thread.version))
            if op[0] == "push":
                thread.node.next = thread.first  # its own node, not yet shared
                self.goto(i, CAS_TOP)
            elif thread.first is None:
                self.t.note(f"T{i}: top is nil: the stack is empty")
                self.finish(i)
            else:
                self.goto(i, AFTER)
        elif thread.pc == AFTER:
            thread.next = thread.first.next
            self.show(i, AFTER, self.name(thread.next))
            self.goto(i, CAS_TOP)
        else:  # CAS_TOP: change the shared top, if it is still the node (and the version) this thread read
            same_node = self.top is thread.first
            if same_node and (thread.version == self.changes or not self.versioned):
                if thread.version != self.changes:
                    self.t.note(f"T{i}: top is {self.name(self.top)}, as it was when T{i} read it, so the compare-and-swap "
                                f"succeeds. But top changed {self.changes - thread.version} times in between: "
                                f"this is not the {self.name(self.top)} that T{i} saw")
                if op[0] == "push":
                    self.top = thread.node
                else:
                    self.top = thread.next
                    self.taken.append(self.value[thread.first.id])
                    self.results.append(self.value[thread.first.id])
                    self.free.append(thread.first)
                    thread.first.mark("frontier")
                self.changes += 1
                self.nodes.pointer("top", self.top)
                if self.versioned:
                    self.t.set("version", self.changes)
                self.show(i, CAS_TOP, "ok")
                self.finish(i)
            else:
                if same_node:
                    self.fail(i, CAS_TOP, f"top is {self.name(self.top)} again, but the version is {self.changes}, "
                                          f"not {thread.version}: the stack changed in between. Read again")
                else:
                    self.fail(i, CAS_TOP, "top has changed. Read again")
                self.retry(i, TOP)

    def contents(self) -> list[int]:
        """The values on the stack, top first, untraced. Follows at most as many links as there are nodes."""
        values = []
        node = self.top
        while node is not None and len(values) < len(self.label):
            values.append(self.value[node.id])
            node = node.next
        return values

    def corrupt(self) -> bool:
        """Is free memory linked into the stack?"""
        node = self.top
        for _ in range(len(self.label) + 1):
            if node is None:
                return False
            if node in self.free:
                return True
            node = node.next
        return True  # more links than nodes: the stack goes round in a circle


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Next step")
    t.legend("target", "Failed compare-and-swap")
    t.legend("done", "Thread finished")
    if input["structure"] == "queue":
        t.legend("visited", "Dummy node")
        queue = MichaelScottQueue(input["initial"], input["threads"], t)
        queue.simulate(input["schedule"])
        t.set("left in the queue", " ".join(str(value) for value in queue.contents()))
    else:
        t.legend("frontier", "Free memory")
        stack = TreiberStack(input["initial"], input["threads"], input["versioned"], t)
        stack.simulate(input["schedule"])
        t.set("left on the stack", " ".join(str(value) for value in stack.contents()))
        if stack.corrupt():
            t.note("The stack is corrupt: top leads to free memory, which the allocator may hand out again at any time")
