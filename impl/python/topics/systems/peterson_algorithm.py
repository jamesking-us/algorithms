"""Peterson's algorithm: mutual exclusion for two threads from plain reads and writes. A thread
raises its flag to say it wants to enter, then gives the turn to the other thread, and waits
while the other's flag is up and the turn is still the other's. Whoever wrote `turn` last waits.
The threads are interleaved one shared-memory step at a time by a schedule: a scripted prefix,
then a seeded random choice."""

from algoviz import Prng, TracedGrid, Tracer

TURN = 2  # rows 0 and 1 of the shared table are the flags
# The steps of each thread's loop.
RAISE, GIVE_TURN, CHECK_FLAG, CHECK_TURN, CRITICAL, LOWER = range(6)
LINES = {
    RAISE: "flag[me] = 1",
    GIVE_TURN: "turn = other",
    CHECK_FLAG: "while flag[other]",
    CHECK_TURN: "and turn == other",
    CRITICAL: "critical section",
    LOWER: "flag[me] = 0",
}
# Peterson's order, and two broken variants: the turn given before the flag is raised, and no turn at all.
PROGRAMS = {
    "peterson": [RAISE, GIVE_TURN, CHECK_FLAG, CHECK_TURN, CRITICAL, LOWER],
    "turn-first": [GIVE_TURN, RAISE, CHECK_FLAG, CHECK_TURN, CRITICAL, LOWER],
    "flags-only": [RAISE, CHECK_FLAG, CRITICAL, LOWER],
}
MAX_STEPS = 200  # the scheduler stops here even if a thread has not finished


class Peterson:
    def __init__(self, variant: str, rounds: int, t: Tracer) -> None:
        self.program = PROGRAMS[variant]
        self.rounds = rounds
        self.t = t
        self.shared = t.table("shared", ["flag[0]", "flag[1]", "turn"], ["value"])
        self.code = t.table("program", ["T0", "T1"], [LINES[step] for step in self.program])
        self.chart = t.plot("critical section", ["threads inside"], "step", "threads")
        for row in range(3):
            self.shared.set(row, 0, 0)
        self.pc = [0, 0]  # the position in the program of each thread's next step
        self.done = [0, 0]  # rounds finished
        self.inside = 0
        self.most = 0
        for i in range(2):
            self.code.mark(i, 0, "active")
        self.chart.add("threads inside", 0, 0)

    def at(self, i: int) -> int:
        return self.program[self.pc[i]]

    def go(self, i: int, step: int) -> None:
        """Move thread i's program counter to `step`, and show where it is."""
        self.code.mark(i, self.pc[i], "idle")
        self.pc[i] = self.program.index(step)
        self.code.mark(i, self.pc[i], "path" if step == CRITICAL else "active")

    def stuck(self) -> bool:
        """Is every unfinished thread spinning on a flag that can no longer change?"""
        for i in range(2):
            if self.done[i] < self.rounds:
                if self.at(i) != CHECK_FLAG or CHECK_TURN in self.program or self.shared.value(1 - i, 0) == 0:
                    return False
        return True

    def step(self, i: int, now: int) -> None:
        """Thread i carries out its next step, which reads or writes one shared variable."""
        other = 1 - i
        at = self.at(i)
        if at == RAISE:
            self.shared.set(i, 0, 1)
            self.go(i, self.program[self.pc[i] + 1])
        elif at == GIVE_TURN:
            self.shared.set(TURN, 0, other)
            self.go(i, self.program[self.pc[i] + 1])
        elif at == CHECK_FLAG:
            if self.shared.get(other, 0) == 0:
                self.enter(i, now)  # the other thread does not want in
            elif CHECK_TURN in self.program:
                self.go(i, CHECK_TURN)
            # otherwise spin on the flag
        elif at == CHECK_TURN:
            if self.shared.get(TURN, 0) == other:
                self.go(i, CHECK_FLAG)  # the other thread has the turn: keep waiting
            else:
                self.enter(i, now)
        elif at == CRITICAL:  # leave the critical section
            self.chart.add("threads inside", now, self.inside)
            self.inside -= 1
            self.chart.add("threads inside", now, self.inside)
            self.go(i, LOWER)
        else:  # LOWER
            self.shared.set(i, 0, 0)
            self.done[i] += 1
            if self.done[i] == self.rounds:
                self.code.mark(i, self.pc[i], "done")
            else:
                self.go(i, self.program[0])

    def enter(self, i: int, now: int) -> None:
        self.go(i, CRITICAL)
        self.chart.add("threads inside", now, self.inside)
        self.inside += 1
        self.chart.add("threads inside", now, self.inside)
        self.most = max(self.most, self.inside)
        if self.inside > 1:
            self.t.note("Both threads are in the critical section: mutual exclusion is broken")

    def simulate(self, schedule: str, seed: int) -> int:
        """Run the threads until both have finished their rounds. Return the most that were ever
        inside the critical section at once."""
        prng = Prng(seed)
        running = -1
        for now in range(1, MAX_STEPS + 1):
            if self.done[0] == self.rounds and self.done[1] == self.rounds:
                break
            if self.stuck():
                self.t.note("Both flags are up and each thread waits for the other's to fall: they wait for ever")
                break
            i = int(schedule[now - 1]) if now <= len(schedule) else prng.next_int(2)
            if self.done[i] == self.rounds:
                i = 1 - i  # a finished thread has nothing left to run
            if i != running:
                running = i
                self.t.set("running", f"T{i}")
            self.step(i, now)
        self.t.set("most inside at once", self.most)
        return self.most


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Next step")
    t.legend("path", "In critical section")
    t.legend("done", "Finished")
    peterson = Peterson(input["variant"], input["rounds"], t)
    peterson.simulate(input["schedule"], input["seed"])
