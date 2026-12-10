"""A readers-writers lock: any number of readers may hold it together, but a writer holds it
alone. With reader preference a reader is let in whenever no writer is writing, so a stream of
overlapping readers can keep a writer out for ever. With writer preference no new reader is let in
while a writer is waiting, so a stream of writers can starve the readers instead. The threads
follow a script: each arrives at a given tick and holds the lock for a given number of ticks."""

from algoviz import Tracer

READING, WRITING, READERS_WAITING, WRITERS_WAITING = range(4)  # rows of the lock table
ARRIVING, WAITING, HOLDING, FINISHED = range(4)


class Lock:
    def __init__(self, policy: str, threads: list[list], ticks: int, t: Tracer) -> None:
        self.policy = policy
        self.names = [thread[0] for thread in threads]
        self.writes = [thread[1] == "write" for thread in threads]
        self.arrive = [thread[2] for thread in threads]
        self.hold = [thread[3] for thread in threads]
        self.t = t
        self.lock = t.table("lock", ["reading", "writing", "readers waiting", "writers waiting"], ["count"])
        self.timeline = t.table("timeline", self.names, [str(tick) for tick in range(ticks)])
        self.ticks = ticks
        self.state = [ARRIVING] * len(threads)
        self.until = [0] * len(threads)  # the tick at which a holder lets go
        self.readers: list[int] = []  # waiting readers, first come first
        self.writers: list[int] = []  # waiting writers, first come first
        self.counts = [0, 0, 0, 0]  # what the lock table shows
        for row in range(4):
            self.lock.set(row, 0, 0)

    def count(self, row: int, value: int) -> None:
        """Show a new value in the lock table if it changed."""
        if self.counts[row] != value:
            self.counts[row] = value
            self.lock.set(row, 0, value)

    def grant(self, i: int, now: int) -> None:
        self.state[i] = HOLDING
        self.until[i] = now + self.hold[i]
        if self.writes[i]:
            self.count(WRITING, 1)
        else:
            self.count(READING, self.counts[READING] + 1)

    def admit(self, now: int) -> None:
        """Let in whoever the policy allows."""
        if self.policy == "writers" and self.writers:
            # A waiting writer goes next, and no new reader may pass it.
            if self.lock.get(WRITING, 0) == 0 and self.lock.get(READING, 0) == 0:
                self.grant(self.writers.pop(0), now)
            return
        if self.readers and self.lock.get(WRITING, 0) == 0:
            while self.readers:  # readers share: all of them go in together
                self.grant(self.readers.pop(0), now)
        if self.writers and self.lock.get(WRITING, 0) == 0 and self.lock.get(READING, 0) == 0:
            self.grant(self.writers.pop(0), now)

    def simulate(self) -> list[int]:
        """Run the script. Return, for each thread, the tick it got the lock, or -1 if it never did."""
        got = [-1] * len(self.names)
        for now in range(self.ticks):
            if all(state == FINISHED for state in self.state):
                break
            self.t.set("tick", now)
            for i in range(len(self.names)):  # holders whose time is up let go
                if self.state[i] == HOLDING and self.until[i] == now:
                    self.state[i] = FINISHED
                    if self.writes[i]:
                        self.count(WRITING, 0)
                    else:
                        self.count(READING, self.counts[READING] - 1)
            for i in range(len(self.names)):  # new arrivals queue up
                if self.state[i] == ARRIVING and self.arrive[i] == now:
                    self.state[i] = WAITING
                    (self.writers if self.writes[i] else self.readers).append(i)
            self.count(READERS_WAITING, len(self.readers))
            self.count(WRITERS_WAITING, len(self.writers))
            self.admit(now)
            self.count(READERS_WAITING, len(self.readers))
            self.count(WRITERS_WAITING, len(self.writers))
            for i in range(len(self.names)):  # this tick's column of the timeline
                if self.state[i] == HOLDING:
                    if got[i] < 0:
                        got[i] = now
                    self.timeline.mark(i, now, "target" if self.writes[i] else "done")
                elif self.state[i] == WAITING:
                    self.timeline.mark(i, now, "frontier")
        for i in range(len(self.names)):
            if got[i] < 0 and self.state[i] == WAITING:
                self.t.note(f"{self.names[i]} has waited since tick {self.arrive[i]} and never got the lock: it is starved")
        return got


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Reading")
    t.legend("target", "Writing")
    t.legend("frontier", "Waiting")
    Lock(input["policy"], input["threads"], input["ticks"], t).simulate()
