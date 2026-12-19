"""MESI cache coherence: several cores each keep copies of memory lines in a private cache, and every
copy is in one of four states. Modified: the only copy, changed, memory is stale. Exclusive: the only
copy, unchanged. Shared: one of several unchanged copies. Invalid: unusable. A core that misses, or
wants to write a line it does not own, puts a message on the shared bus; every other cache watches the
bus (snoops) and gives up or downgrades its copy, writing a modified line back to memory first. So at
any moment a line has either one writer or any number of readers."""

from algoviz import TracedGrid, TracedQueue, Tracer

READ, READ_EXCLUSIVE, INVALIDATE, WRITE_BACK = range(4)  # bus messages, as counted
MESSAGES = ["read", "read-excl", "invalidate", "write-back"]
MARKS = {"M": "path", "E": "done", "S": "tree", "I": "rejected"}


class Line:
    """One line of a core's cache: which memory line it holds, in what state, and the words."""

    def __init__(self, words: int) -> None:
        self.line = -1  # the memory line held, -1 if none
        self.state = "I"
        self.data = [0] * words


class Bus:
    """The memory, the cores' caches and the bus that joins them."""

    def __init__(self, cores: int, slots: int, lines: int, words: int, t: Tracer) -> None:
        self.t = t
        self.slots = slots
        self.memory = [[0] * words for _ in range(lines)]
        self.caches = [[Line(words) for _ in range(slots)] for _ in range(cores)]
        self.table: TracedGrid = t.table("caches", [f"core {c}" for c in range(cores)] + ["memory"],
                                         [chr(ord("A") + line) for line in range(lines)])
        self.messages: TracedGrid = t.table("bus messages", MESSAGES, ["sent"])
        self.count = [0, 0, 0, 0]
        self.explained: set[str] = set()
        for message in range(len(MESSAGES)):
            self.messages.set(message, 0, 0)
        for line in range(lines):
            self.show_memory(line)

    def explain(self, key: str, text: str) -> None:
        """A note the first time each situation arises."""
        if key not in self.explained:
            self.explained.add(key)
            self.t.note(text)

    def send(self, message: int) -> None:
        self.count[message] += 1
        self.messages.set(message, 0, self.count[message])

    def show_memory(self, line: int) -> None:
        self.table.set_text(len(self.caches), line, ",".join(str(word) for word in self.memory[line]))

    def show(self, core: int, entry: Line) -> None:
        """Draw a core's copy of a line: its state, and its words if they can be used."""
        text = entry.state if entry.state == "I" else entry.state + " " + ",".join(str(word) for word in entry.data)
        self.table.set_text(core, entry.line, text)
        self.table.mark(core, entry.line, MARKS[entry.state])

    def set_state(self, core: int, entry: Line, state: str) -> None:
        entry.state = state
        self.show(core, entry)

    def write_back(self, core: int, entry: Line) -> None:
        """A modified copy goes back to memory, which is up to date again."""
        self.send(WRITE_BACK)
        self.memory[entry.line] = list(entry.data)
        self.show_memory(entry.line)

    def make_room(self, core: int, line: int) -> Line:
        """The slot of `core`'s cache where `line` goes, emptied if it holds another line."""
        entry = self.caches[core][line % self.slots]
        if entry.line != line and entry.line >= 0:
            name = chr(ord("A") + entry.line)
            if entry.state == "M":
                self.explain("evict", f"Core {core} needs the slot that holds line {name}, which it has "
                                      f"modified: it writes {name} back to memory before dropping it")
                self.write_back(core, entry)
            self.table.clear(core, entry.line)
            self.table.mark(core, entry.line, "idle")
            entry.line = -1
            entry.state = "I"
        return entry

    def snoop(self, core: int, line: int, exclusive: bool) -> bool:
        """Every other cache sees `core`'s message about `line`: a modified copy is written back; for a
        read the copies become shared, for a read-exclusive or an invalidate they become invalid.
        Returns whether any other cache held a copy."""
        name = chr(ord("A") + line)
        shared = False
        for other in range(len(self.caches)):
            entry = self.caches[other][line % self.slots]
            if other == core or entry.line != line or entry.state == "I":
                continue
            shared = True
            if entry.state == "M":
                self.explain("flush", f"Core {other} holds {name} modified, so memory is stale: it writes the "
                                      f"line back as it answers core {core}")
                self.write_back(other, entry)
            if exclusive:
                self.set_state(other, entry, "I")
            elif entry.state != "S":
                self.set_state(other, entry, "S")
        return shared

    def read(self, core: int, address: int, words: int) -> None:
        line, word = address // words, address % words
        name = chr(ord("A") + line)
        entry = self.caches[core][line % self.slots]
        if entry.line == line and entry.state != "I":
            self.t.set("bus", f"nothing: core {core} has {name} ({entry.state})")
            return
        entry = self.make_room(core, line)
        self.t.set("bus", f"core {core}: read {name}")
        self.send(READ)
        shared = self.snoop(core, line, False)
        entry.line = line
        entry.data = list(self.memory[line])
        self.set_state(core, entry, "S" if shared else "E")
        if not shared:
            self.explain("exclusive", f"No other cache has {name}: core {core} gets it Exclusive, and may "
                                      f"later write it without asking anyone")
        else:
            self.explain("shared", f"Another cache has {name} too: both copies are Shared, and either core "
                                   f"must ask before writing")

    def write(self, core: int, address: int, words: int, value: int) -> None:
        line, word = address // words, address % words
        name = chr(ord("A") + line)
        entry = self.caches[core][line % self.slots]
        if entry.line == line and entry.state in ("M", "E"):
            if entry.state == "E":
                self.explain("silent", f"Core {core} holds {name} Exclusive: it writes without a bus message, "
                                       f"and the line becomes Modified")
            self.t.set("bus", f"nothing: core {core} owns {name}")
        elif entry.line == line and entry.state == "S":
            self.t.set("bus", f"core {core}: invalidate {name}")
            self.send(INVALIDATE)
            self.snoop(core, line, True)
            self.explain("invalidate", f"Core {core} has {name} Shared: before writing it tells the other caches "
                                       f"to drop their copies")
        else:
            entry = self.make_room(core, line)
            self.t.set("bus", f"core {core}: read-exclusive {name}")
            self.send(READ_EXCLUSIVE)
            self.snoop(core, line, True)
            entry.line = line
            entry.data = list(self.memory[line])
            self.explain("rfo", f"Core {core} does not have {name}: it reads it for ownership, which "
                                f"invalidates every other copy in the same message")
        entry.data[word] = value
        self.set_state(core, entry, "M")


def describe(op: list, words: int) -> str:
    """An operation as it is shown in the program queue, such as "c1 write A0=5"."""
    where = chr(ord("A") + op[2] // words) + str(op[2] % words)
    if op[1] == "read":
        return f"c{op[0]} read {where}"
    return f"c{op[0]} write {where}={op[3]}"


def run(input: dict, t: Tracer) -> None:
    t.legend("path", "Modified")
    t.legend("done", "Exclusive")
    t.legend("tree", "Shared")
    t.legend("rejected", "Invalid")
    words = input["words"]
    bus = Bus(input["cores"], input["slots"], input["lines"], words, t)
    program: TracedQueue = t.symbol_queue("program")
    for op in input["ops"]:
        program.push(describe(op, words))
    for op in input["ops"]:
        program.pop()
        if op[1] == "read":
            bus.read(op[0], op[2], words)
        else:
            bus.write(op[0], op[2], words, op[3])
    t.set("bus", None)
    t.note(f"Bus messages: {sum(bus.count)} for {len(input['ops'])} operations, "
           f"{bus.count[WRITE_BACK]} of them write-backs to memory")
