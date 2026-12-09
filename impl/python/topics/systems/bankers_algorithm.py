"""Banker's algorithm: grant a request for resources only if the state afterwards is safe, that
is, if there is still an order in which every process can be given the rest of its maximum claim,
finish, and hand back everything it holds. The safety check searches for that order."""

from algoviz import TracedGrid, Tracer

AVAILABLE, WORK = 0, 1  # rows of the "available" table


class Banker:
    def __init__(self, t: Tracer, allocation: TracedGrid, maximum: TracedGrid, available: list[int],
                 processes: list[str], resources: list[str]) -> None:
        self.t = t
        self.allocation = allocation
        self.processes = processes
        self.n = allocation.rows()
        self.m = allocation.cols()
        self.need = t.table("need", processes, resources)
        self.available = t.table("available", ["available", "work"], resources)
        self.sequence = t.queue("safe sequence")
        self.marked = [[False] * self.m for _ in range(self.n)]  # need cells that carry a mark
        for i in range(self.n):
            for r in range(self.m):
                most = maximum.get(i, r)
                held = allocation.get(i, r)
                self.need.set(i, r, most - held)  # what process i may still ask for
        for r in range(self.m):
            self.available.set(AVAILABLE, r, available[r])

    def is_safe(self) -> bool:
        """Look for an order in which every process can finish. Work starts as what is available;
        a process whose need fits in it can finish, and then its allocation joins the work."""
        self.clear_marks()
        while not self.sequence.empty():
            self.sequence.pop()
        for r in range(self.m):
            self.available.set(WORK, r, self.available.value(AVAILABLE, r))
        finished = [False] * self.n
        count = 0
        progress = True
        while progress:
            progress = False
            for i in range(self.n):
                if finished[i] or not self.fits(i):
                    continue
                for r in range(self.m):
                    work = self.available.value(WORK, r)
                    held = self.allocation.get(i, r)
                    self.available.set(WORK, r, work + held)  # P_i finishes and releases everything
                    self.mark(i, r, "done")
                finished[i] = True
                self.sequence.push(i)
                count += 1
                progress = True
        return count == self.n

    def fits(self, i: int) -> bool:
        """Does process i's remaining need fit in the work vector?"""
        for r in range(self.m):
            need = self.need.get(i, r)
            work = self.available.value(WORK, r)
            if need > work:
                self.mark(i, r, "frontier")  # short of this resource, for now
                return False
        return True

    def request(self, i: int, amounts: list[int]) -> bool:
        """Process i asks for `amounts`. Grant it only if it stays within i's claim, is available
        now, and leaves the system in a safe state."""
        for r in range(self.m):
            if amounts[r] > self.need.value(i, r):
                self.t.note(f"{self.processes[i]} asks for more than its maximum claim: an error, refused")
                return False
        for r in range(self.m):
            if amounts[r] > self.available.value(AVAILABLE, r):
                self.t.note(f"Not enough is available now: {self.processes[i]} must wait")
                return False
        self.move(i, amounts, 1)  # pretend to grant it
        if self.is_safe():
            self.t.note(f"Still safe: {self.processes[i]}'s request is granted")
            return True
        self.t.note(f"No safe order would remain: {self.processes[i]} must wait, and the request is rolled back")
        self.move(i, amounts, -1)
        return False

    def move(self, i: int, amounts: list[int], sign: int) -> None:
        """Hand `amounts` to process i (sign 1) or take them back (sign -1)."""
        for r in range(self.m):
            delta = sign * amounts[r]
            if delta == 0:
                continue
            self.available.set(AVAILABLE, r, self.available.value(AVAILABLE, r) - delta)
            self.allocation.set(i, r, self.allocation.value(i, r) + delta)
            self.need.set(i, r, self.need.value(i, r) - delta)

    def mark(self, i: int, r: int, state: str) -> None:
        self.need.mark(i, r, state)
        self.marked[i][r] = True

    def clear_marks(self) -> None:
        for i in range(self.n):
            for r in range(self.m):
                if self.marked[i][r]:
                    self.need.mark(i, r, "idle")
                    self.marked[i][r] = False


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Can finish")
    t.legend("frontier", "Short")
    t.legend("target", "Granted")
    t.legend("rejected", "Refused")
    allocation = t.grid("allocation", input["allocation"])
    maximum = t.grid("max", input["max"])
    processes = input["allocation"]["row_labels"]
    resources = input["allocation"]["col_labels"]
    banker = Banker(t, allocation, maximum, input["available"], processes, resources)
    requests = input["requests"]
    table = t.table("requests", [processes[process] for process, _ in requests], resources)
    for k, (process, amounts) in enumerate(requests):
        for r in range(banker.m):
            table.set(k, r, amounts[r])

    if banker.is_safe():
        t.note("The starting state is safe")
    else:
        t.note("The starting state is not safe: no order lets every process finish")
    for k, (process, amounts) in enumerate(requests):
        for r in range(banker.m):
            table.mark(k, r, "active")
        granted = banker.request(process, amounts)
        for r in range(banker.m):
            table.mark(k, r, "target" if granted else "rejected")
