"""External merge sort: sort data that does not fit in memory by sorting memory-sized chunks, then merging them."""

from algoviz import TracedArray, Tracer

Run = tuple[int, int]  # the first and last position of a sorted run on a disk


class ExternalMergeSort:
    """The data is on a disk and only `memory_size` values fit in memory at once.

    A merge takes up to `fan_in` runs at a time. It keeps the front value of each in memory and
    uses the slots that are left as an output buffer, so it needs 2 <= fan_in < memory_size.
    """

    def __init__(self, t: Tracer, values: list[int], memory_size: int, fan_in: int) -> None:
        self.t = t
        self.n = len(values)
        # The data starts on disk A. Each merge pass reads one disk and writes the other.
        self.disks: list[TracedArray] = [t.array("disk A", values), t.array("disk B", [0] * self.n)]
        self.memory = t.array("memory", [0] * memory_size)
        self.memory_size = memory_size
        self.fan_in = fan_in
        self.passes = 0
        self.reads = 0  # values read from a disk
        self.writes = 0  # values written to a disk
        self.disks[1].extent(0, self.n)
        self.memory.extent(0, memory_size)

    def sort(self) -> int:
        """Sort the data and return which disk it ends up on: 0 for A, 1 for B."""
        runs = self.make_runs()
        source = 0
        while len(runs) > 1:
            runs = self.merge_pass(source, runs)
            source = 1 - source
        result = self.disks[source]
        if self.n > 0:
            result.range(run_name(0), 0, -1)
        for i in range(self.n):
            result.mark(i, "done")
        return source

    def make_runs(self) -> list[Run]:
        """Pass 1: read a memory-load at a time, sort it in memory and write it back as a run."""
        self.start_pass("read the input one memory-load at a time, sort it, and write it back as a run")
        disk, memory = self.disks[0], self.memory
        runs: list[Run] = []
        for lo in range(0, self.n, self.memory_size):
            hi = min(lo + self.memory_size, self.n) - 1
            disk.range("chunk", lo, hi)
            for i in range(lo, hi + 1):
                memory.set(i - lo, disk.get(i))
            self.reads += hi - lo + 1
            self.show_io()
            insertion_sort(memory, hi - lo + 1)
            for i in range(lo, hi + 1):
                disk.set(i, memory.peek(i - lo))
            self.writes += hi - lo + 1
            self.show_io()
            memory.extent(0, self.memory_size)
            disk.range(run_name(len(runs)), lo, hi)
            runs.append((lo, hi))
        if self.n > 0:
            disk.range("chunk", 0, -1)
        return runs

    def merge_pass(self, source: int, runs: list[Run]) -> list[Run]:
        """Merge the runs on one disk, fan_in at a time, into longer runs on the other. Return the new runs."""
        self.start_pass(f"merge the runs {self.fan_in} at a time onto {'disk B' if source == 0 else 'disk A'}")
        target = self.disks[1 - source]
        merged: list[Run] = []
        for first in range(0, len(runs), self.fan_in):
            count = min(self.fan_in, len(runs) - first)
            merged.append(self.merge(self.disks[source], runs, first, count, target, len(merged)))
        self.disks[source].extent(0, self.n)  # the old runs are no longer needed: their space is free again
        return merged

    def merge(self, source: TracedArray, runs: list[Run], first: int, count: int, target: TracedArray, index: int) -> Run:
        """Merge runs[first .. first+count-1] of the source into one run at the same positions of the target."""
        memory = self.memory
        start, end = runs[first][0], runs[first + count - 1][1]
        capacity = self.memory_size - count  # the output buffer is whatever the run fronts leave free
        target.range(run_name(index), start, end)  # where the merged run will be
        memory.range("fronts", 0, count - 1)
        memory.range("output buffer", count, self.memory_size - 1)
        next_unread = [runs[first + r][0] for r in range(count)]
        for r in range(count):  # slot r of memory holds the front value of the r-th of these runs
            self.read_front(source, r, first + r, next_unread[r], runs[first + r][1])
            next_unread[r] += 1
        live = list(range(count))  # the runs that still have a front value in memory
        written = start  # where on the target the next value goes
        buffered = 0
        while live:
            best = live[0]
            for r in live[1:]:
                if memory.less(r, best):  # strictly smaller, so equal values leave in the order of their runs
                    best = r
            memory.set(count + buffered, memory.peek(best))
            buffered += 1
            if next_unread[best] <= runs[first + best][1]:
                self.read_front(source, best, first + best, next_unread[best], runs[first + best][1])
                next_unread[best] += 1
            else:
                memory.mark(best, "rejected")  # this run is used up
                live.remove(best)
            if buffered == capacity or not live:  # the buffer is full, or nothing more is coming: write it out
                for i in range(buffered):
                    target.set(written + i, memory.peek(count + i))
                memory.extent(count, self.memory_size)
                self.writes += buffered
                self.show_io()
                written += buffered
                buffered = 0
        for r in range(count):
            memory.mark(r, "idle")
        memory.range("fronts", 0, -1)
        memory.range("output buffer", 0, -1)
        memory.extent(0, self.memory_size)
        return (start, end)

    def read_front(self, source: TracedArray, slot: int, run: int, position: int, last: int) -> None:
        """Read the value at `position` of a run into its slot in memory. The run now starts one further on."""
        self.memory.set(slot, source.get(position))
        self.reads += 1
        source.range(run_name(run), position + 1, last)

    def start_pass(self, what: str) -> None:
        self.passes += 1
        self.t.set("passes", self.passes)
        self.t.note(f"Pass {self.passes}: {what}")

    def show_io(self) -> None:
        self.t.set("disk I/O", f"{self.reads} read, {self.writes} written")


def insertion_sort(a: TracedArray, n: int) -> None:
    """Sort a[0..n-1] in memory. Any in-memory sort will do here."""
    for i in range(1, n):
        j = i
        while j > 0 and a.less(j, j - 1):
            a.swap(j - 1, j)
            j -= 1


def run_name(index: int) -> str:
    """What a run is called on screen: "1st run" is the leftmost on its disk."""
    suffixes = ["st", "nd", "rd"]
    return f"{index + 1}{suffixes[index] if index < 3 else 'th'} run"


def run(input: dict, t: Tracer) -> None:
    ExternalMergeSort(t, input["values"], input["memory"], input["fan_in"]).sort()
