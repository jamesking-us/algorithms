"""Tomasulo's algorithm: instructions are issued in program order into reservation stations, and each
starts executing as soon as its operands are ready, whatever came before it. A station waiting for an
operand records which station will produce it (a tag) instead of a register name, and the register
status table says which station will write each register: this renaming removes the false
write-after-read and write-after-write hazards, so only true data dependences make an instruction wait.
Finished results are broadcast on a common data bus, one a cycle, to every station and register waiting
for that tag."""

from algoviz import TracedGrid, Tracer

LATENCY = {"ADD": 2, "SUB": 2, "MUL": 4, "DIV": 8}  # cycles of execution
ISSUE, EXECUTE, WRITE = range(3)  # columns of the instructions table
OP, VJ, VK, QJ, QK, LEFT = range(6)  # columns of the stations table
VALUE, WAITING = range(2)  # rows of the registers table
REGISTERS = 8


def compute(op: str, a: int, b: int) -> int:
    if op == "ADD":
        return a + b
    if op == "SUB":
        return a - b
    if op == "MUL":
        return a * b
    if b == 0:
        return 0  # this toy machine defines x / 0 as 0
    quotient = abs(a) // abs(b)  # division truncates toward zero, as in the other languages
    return -quotient if (a < 0) != (b < 0) else quotient


class Station:
    """A reservation station: the instruction it holds, and for each operand a value or the tag of the
    station that will produce it."""

    def __init__(self, name: str, kind: str) -> None:
        self.name = name
        self.kind = kind  # "add" for ADD and SUB, "mul" for MUL and DIV
        self.busy = False
        self.instruction = -1
        self.op = ""
        self.sources = (0, 0)  # the registers it reads, to explain renaming
        self.vj = self.vk = 0
        self.qj = self.qk = ""  # "" when the value is present
        self.ready_at = 0  # the cycle its last operand arrived; it may start the cycle after
        self.started = 0  # 0 until execution starts
        self.left = 0
        self.finished = 0  # the cycle execution finished, 0 until then
        self.result = 0


class Machine:
    def __init__(self, program: list[list[str]], values: list[int], adders: int, multipliers: int, t: Tracer) -> None:
        self.t = t
        self.broadcasting = False  # the common data bus variable is showing a result
        self.program = program
        labels = [f"{i + 1} {op[0]} {op[1]},{op[2]},{op[3]}" for i, op in enumerate(program)]
        self.instructions: TracedGrid = t.table("instructions", labels, ["issue", "execute", "write"])
        self.stations = [Station(f"Add{k + 1}", "add") for k in range(adders)] + \
                        [Station(f"Mult{k + 1}", "mul") for k in range(multipliers)]
        self.table: TracedGrid = t.table("stations", [s.name for s in self.stations], ["op", "Vj", "Vk", "Qj", "Qk", "left"])
        self.registers: TracedGrid = t.table("registers", ["value", "waiting for"], [f"F{r}" for r in range(REGISTERS)])
        self.value = list(values)
        self.status = [""] * REGISTERS  # the tag of the station that will write each register
        for r in range(REGISTERS):
            self.registers.set(VALUE, r, values[r])
        self.issued = 0
        self.written = 0
        self.explained: set[str] = set()

    def explain(self, key: str, text: str) -> None:
        if key not in self.explained:
            self.explained.add(key)
            self.t.note(text)

    def write_result(self, cycle: int) -> None:
        """The oldest finished instruction broadcasts its result on the common data bus."""
        best = None
        for s in self.stations:
            if s.busy and 0 < s.finished < cycle and (best is None or s.instruction < best.instruction):
                best = s
        if best is None:
            if self.broadcasting:
                self.broadcasting = False
                self.t.set("common data bus", None)
            return
        self.instructions.set(best.instruction, WRITE, cycle)
        self.instructions.mark(best.instruction, WRITE, "done")
        self.broadcasting = True
        self.t.set("common data bus", f"{best.name} = {best.result}")
        for k, s in enumerate(self.stations):
            if s.busy and s.qj == best.name:
                s.vj, s.qj, s.ready_at = best.result, "", cycle
                self.table.clear(k, QJ)
                self.table.set(k, VJ, best.result)
            if s.busy and s.qk == best.name:
                s.vk, s.qk, s.ready_at = best.result, "", cycle
                self.table.clear(k, QK)
                self.table.set(k, VK, best.result)
        target = int(self.program[best.instruction][1][1:])
        if self.status[target] == best.name:
            self.status[target] = ""
            self.value[target] = best.result
            self.registers.set(VALUE, target, best.result)
            self.registers.clear(WAITING, target)
        else:
            self.explain("waw", f"A later instruction has taken over F{target} since {best.name} issued, so this "
                                f"result goes only to the stations waiting for {best.name}, never into F{target}: "
                                f"the write-after-write hazard is gone")
        k = self.stations.index(best)
        for column in range(6):
            self.table.clear(k, column)
        self.table.mark(k, OP, "idle")
        best.busy = False
        self.written += 1

    def execute(self, cycle: int) -> None:
        """Every station whose operands are all present counts down its latency."""
        for k, s in enumerate(self.stations):
            if not s.busy or s.finished > 0 or s.qj != "" or s.qk != "" or s.ready_at >= cycle:
                continue
            if s.started == 0:
                s.started = cycle
                s.left = LATENCY[s.op]
                self.instructions.set_text(s.instruction, EXECUTE, f"{cycle}-")
                self.instructions.mark(s.instruction, EXECUTE, "active")
                self.table.mark(k, OP, "active")
            s.left -= 1
            self.table.set(k, LEFT, s.left)
            if s.left == 0:
                s.finished = cycle
                s.result = compute(s.op, s.vj, s.vk)
                self.instructions.set_text(s.instruction, EXECUTE, f"{s.started}-{cycle}")
                self.instructions.mark(s.instruction, EXECUTE, "idle")
                self.table.mark(k, OP, "target")

    def issue(self, cycle: int) -> None:
        """The next instruction in program order goes to a free station of its kind, if there is one."""
        if self.issued == len(self.program):
            return
        op, dest, left, right = self.program[self.issued]
        kind = "add" if op in ("ADD", "SUB") else "mul"
        free = -1
        for k, s in enumerate(self.stations):
            if s.kind == kind and not s.busy:
                free = k
                break
        if free < 0:
            self.explain("stall", f"No {'add' if kind == 'add' else 'multiply'} station is free: instruction "
                                  f"{self.issued + 1} cannot issue, and the ones behind it wait too, since issue is in order")
            return
        s = self.stations[free]
        d, j, k = int(dest[1:]), int(left[1:]), int(right[1:])
        for other in self.stations:  # does a waiting instruction still need the old value of dest?
            if other.busy and other.started == 0 and d in other.sources:
                tag = other.qj if other.sources[0] == d else other.qk
                held = f"the value of F{d}" if tag == "" else f"the tag {tag}"
                self.explain("war", f"{other.name} has not started and reads F{d}, which instruction {self.issued + 1} "
                                    f"is about to overwrite. It already holds {held}, so the overwrite may go "
                                    f"ahead: the write-after-read hazard is gone")
        s.busy, s.instruction, s.op, s.sources = True, self.issued, op, (j, k)
        s.started = s.finished = 0
        s.ready_at = cycle
        self.instructions.set(self.issued, ISSUE, cycle)
        self.table.set_text(free, OP, f"{self.issued + 1} {op}")
        self.table.mark(free, OP, "frontier")
        if self.status[j] != "":
            s.qj = self.status[j]
            self.table.set_text(free, QJ, s.qj)
        else:
            s.qj, s.vj = "", self.registers.get(VALUE, j)
            self.table.set(free, VJ, s.vj)
        if self.status[k] != "":
            s.qk = self.status[k]
            self.table.set_text(free, QK, s.qk)
        else:
            s.qk, s.vk = "", self.registers.get(VALUE, k)
            self.table.set(free, VK, s.vk)
        self.status[d] = s.name
        self.registers.set_text(WAITING, d, s.name)
        self.issued += 1

    def run(self) -> int:
        """Cycle until every instruction has written its result. Returns the number of cycles."""
        cycle = 0
        while self.written < len(self.program):
            cycle += 1
            self.t.set("cycle", cycle)
            self.write_result(cycle)
            self.execute(cycle)
            self.issue(cycle)
        return cycle


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Waiting for an operand")
    t.legend("active", "Executing")
    t.legend("target", "Result waiting for the bus")
    t.legend("done", "Result written")
    program = input["program"]
    machine = Machine(program, input["registers"], input["adders"], input["multipliers"], t)
    cycles = machine.run()
    serial = sum(LATENCY[op[0]] + 2 for op in program)
    t.note(f"{len(program)} instructions in {cycles} cycles; one at a time, issue, execute and write would take {serial}")
