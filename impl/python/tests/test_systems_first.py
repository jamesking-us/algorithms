"""CPU scheduling, round robin, the multilevel feedback queue, page replacement, the clock and
free-list allocation, each checked against an independent model."""

import io
import json
from collections import OrderedDict, deque
from functools import lru_cache

from hypothesis import example, given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.systems import clock_page_replacement, cpu_scheduling, multilevel_feedback_queue, page_replacement
from topics.systems.free_list_allocation import FreeListAllocator
from topics.systems.round_robin_scheduling import round_robin


def events(run, *args) -> list[dict]:
    """Run a topic with a recording tracer and return its events."""
    out = io.StringIO()
    run(*args, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def gantt_rows(trace: list[dict], id: str = "gantt") -> list[list]:
    """The final contents of a table, None where nothing was written."""
    rows = None
    for event in trace:
        if event["op"] == "grid.new" and event["id"] == id:
            rows = [[None] * event["cols"] for _ in range(event["rows"])]
        elif event["op"] == "grid.set" and event["id"] == id:
            rows[event["r"]][event["c"]] = event["value"]
    return rows


jobs_strategy = st.lists(st.tuples(st.integers(0, 12), st.integers(1, 8)).map(list), min_size=1, max_size=7)


# -- FCFS, SJF and SRTF ----------------------------------------------------------------


def reference_waits(jobs: list[list[int]], policy: str) -> list[int]:
    """Waiting times from a direct simulation: at each step pick, among the jobs that have
    arrived, the one the policy prefers, breaking ties by job number."""
    n = len(jobs)
    remaining = [burst for _, burst in jobs]
    completion = [0] * n
    time = 0
    current = None
    while any(remaining):
        ready = [j for j in range(n) if jobs[j][0] <= time and remaining[j] > 0]
        if not ready:
            time += 1
            continue
        if policy == "FCFS":
            key = lambda j: (jobs[j][0], j)
        elif policy == "SJF":
            key = lambda j: (jobs[j][1], j)
        else:
            key = lambda j: (remaining[j], j)
        best = min(ready, key=key)
        if current is None or remaining[current] == 0:
            current = best
        elif policy == "SRTF" and remaining[best] < remaining[current]:
            current = best
        remaining[current] -= 1
        time += 1
        if remaining[current] == 0:
            completion[current] = time
    return [completion[j] - jobs[j][0] - jobs[j][1] for j in range(n)]


@given(jobs_strategy)
@example([[0, 10], [1, 2], [2, 1], [3, 3]])  # the convoy
@example([[0, 4], [0, 2], [0, 2], [3, 1], [11, 2]])  # ties and an idle gap
def test_cpu_scheduling_matches_a_direct_simulation(jobs):
    waits = cpu_scheduling.compare(jobs, Tracer.none())
    for row, policy in enumerate(cpu_scheduling.POLICIES):
        assert waits[row] == reference_waits(jobs, policy)
    # Shortest remaining time first minimises the total wait over every schedule.
    assert sum(waits[2]) <= sum(waits[1]) and sum(waits[2]) <= sum(waits[0])


@given(jobs_strategy)
def test_cpu_scheduling_gantt_gives_every_job_its_burst(jobs):
    rows = gantt_rows(events(cpu_scheduling.compare, jobs))
    for row in rows:
        assert len(row) == cpu_scheduling.finish_time(jobs)
        for j, (arrival, burst) in enumerate(jobs):
            slots = [time for time, value in enumerate(row) if value == j + 1]
            assert len(slots) == burst
            assert min(slots) >= arrival


def test_sjf_is_best_without_preemption_when_all_arrive_together():
    jobs = [[0, 6], [0, 8], [0, 7], [0, 3]]
    waits = cpu_scheduling.compare(jobs, Tracer.none())
    assert waits[1] == [3, 16, 9, 0]
    assert sum(waits[1]) < sum(waits[0])


# -- round robin -----------------------------------------------------------------------


def reference_round_robin(jobs: list[list[int]], quantum: int) -> tuple[list[int], int]:
    """Slice by slice with a deque: jobs that arrive during a slice queue up before the job
    that was running."""
    n = len(jobs)
    order = sorted(range(n), key=lambda j: (jobs[j][0], j))
    remaining = [burst for _, burst in jobs]
    completion = [0] * n
    queue: deque[int] = deque()
    arrived = 0
    time = 0
    dispatched = []

    def admit(until: int) -> None:
        nonlocal arrived
        while arrived < n and jobs[order[arrived]][0] <= until:
            queue.append(order[arrived])
            arrived += 1

    admit(time)
    while arrived < n or queue:
        if not queue:
            time = jobs[order[arrived]][0]
            admit(time)
            continue
        job = queue.popleft()
        dispatched.append(job)
        run = min(quantum, remaining[job])
        time += run
        remaining[job] -= run
        admit(time)
        if remaining[job]:
            queue.append(job)
        else:
            completion[job] = time
    switches = sum(1 for a, b in zip(dispatched, dispatched[1:]) if a != b)
    return completion, switches


@given(jobs_strategy, st.integers(1, 9))
@example([[0, 5], [1, 3], [2, 8], [3, 2]], 1)
def test_round_robin_matches_a_slice_by_slice_model(jobs, quantum):
    assert round_robin(jobs, quantum, Tracer.none()) == reference_round_robin(jobs, quantum)


@given(jobs_strategy)
def test_round_robin_with_a_huge_quantum_is_fcfs(jobs):
    completion, _ = round_robin(jobs, 100, Tracer.none())
    fcfs = cpu_scheduling.compare(jobs, Tracer.none())[0]
    assert [completion[j] - arrival - burst for j, (arrival, burst) in enumerate(jobs)] == fcfs


# -- multilevel feedback queue ---------------------------------------------------------


def reference_mlfq(jobs: list[dict], quanta: list[int], boost: int) -> tuple[list[int], dict]:
    """The same rules written as a state machine over a dict of job records."""
    state = {j: {"level": 0, "burst": 0, "left": job["bursts"][0], "wake": None, "done": None} for j, job in enumerate(jobs)}
    queues = [deque() for _ in quanta]
    cells = {}
    time = 0
    running, used = None, 0
    while any(record["done"] is None for record in state.values()):
        if boost and time and time % boost == 0:
            for k in range(1, len(quanta)):
                queues[0].extend(queues[k])
                queues[k].clear()
            for record in state.values():
                record["level"] = 0
            used = 0
        for j, job in enumerate(jobs):
            if job["arrival"] == time or state[j]["wake"] == time:
                state[j]["wake"] = None
                queues[state[j]["level"]].append(j)
        if running is not None and any(queues[k] for k in range(state[running]["level"])):
            queues[state[running]["level"]].append(running)
            running = None
        if running is None:
            nonempty = [k for k in range(len(quanta)) if queues[k]]
            if nonempty:
                running, used = queues[nonempty[0]].popleft(), 0
        if running is None:
            time += 1
            continue
        record = state[running]
        cells[(running, time)] = record["level"]
        record["left"] -= 1
        used += 1
        time += 1
        if record["left"] == 0:
            record["burst"] += 1
            if record["burst"] == len(jobs[running]["bursts"]):
                record["done"] = time
            else:
                record["left"] = jobs[running]["bursts"][record["burst"]]
                record["wake"] = time + jobs[running]["io"]
            running = None
        elif used == quanta[record["level"]]:
            record["level"] = min(record["level"] + 1, len(quanta) - 1)
            queues[record["level"]].append(running)
            running = None
    return [state[j]["done"] for j in range(len(jobs))], cells


mlfq_jobs = st.lists(
    st.fixed_dictionaries({
        "arrival": st.integers(0, 6),
        "bursts": st.lists(st.integers(1, 6), min_size=1, max_size=4),
        "io": st.integers(0, 4),
    }),
    min_size=1,
    max_size=4,
)


@given(mlfq_jobs, st.lists(st.integers(1, 6), min_size=1, max_size=4), st.integers(0, 12))
def test_mlfq_matches_a_state_machine(jobs, quanta, boost):
    end = max(multilevel_feedback_queue.mlfq(jobs, quanta, boost, multilevel_feedback_queue.horizon(jobs), Tracer.none()))
    trace = events(multilevel_feedback_queue.mlfq, jobs, quanta, boost, end)
    completion, cells = reference_mlfq(jobs, quanta, boost)
    assert max(completion) == end
    rows = gantt_rows(trace)
    assert {(j, time): value for j, row in enumerate(rows) for time, value in enumerate(row) if value is not None} == cells
    for j, job in enumerate(jobs):
        # Every unit of work is done once, and one job at a time holds the CPU.
        assert sum(1 for value in rows[j] if value is not None) == sum(job["bursts"])
    for time in range(end):
        assert sum(1 for row in rows if row[time] is not None) <= 1


def test_mlfq_keeps_an_interactive_job_on_top():
    jobs = [{"arrival": 0, "bursts": [12], "io": 0}, {"arrival": 2, "bursts": [1, 1, 1, 1, 1], "io": 2}]
    _, cells = reference_mlfq(jobs, [1, 2, 4], 0)
    assert {level for (j, _), level in cells.items() if j == 1} == {0}
    assert max(level for (j, _), level in cells.items() if j == 0) == 2


# -- page replacement ------------------------------------------------------------------


def fifo_faults(references: list[int], frames: int) -> int:
    loaded: deque[int] = deque()
    faults = 0
    for page in references:
        if page not in loaded:
            faults += 1
            if len(loaded) == frames:
                loaded.popleft()
            loaded.append(page)
    return faults


def lru_faults(references: list[int], frames: int) -> int:
    cache: OrderedDict[int, None] = OrderedDict()
    faults = 0
    for page in references:
        if page in cache:
            cache.move_to_end(page)
        else:
            faults += 1
            if len(cache) == frames:
                cache.popitem(last=False)
            cache[page] = None
    return faults


def fewest_faults(references: list[int], frames: int) -> int:
    """The true minimum over every possible choice of victim, by exhaustive search."""

    @lru_cache(maxsize=None)
    def best(i: int, loaded: frozenset) -> int:
        if i == len(references):
            return 0
        page = references[i]
        if page in loaded:
            return best(i + 1, loaded)
        if len(loaded) < frames:
            return 1 + best(i + 1, loaded | {page})
        return 1 + min(best(i + 1, (loaded - {victim}) | {page}) for victim in loaded)

    return best(0, frozenset())


references_strategy = st.lists(st.integers(0, 6), min_size=1, max_size=12)


@given(references_strategy, st.integers(1, 4))
@example([1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5], 3)
@example([1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5], 4)
def test_page_replacement_fault_counts(references, frames):
    assert page_replacement.simulate("FIFO", references, frames, Tracer.none()) == fifo_faults(references, frames)
    assert page_replacement.simulate("LRU", references, frames, Tracer.none()) == lru_faults(references, frames)
    assert page_replacement.simulate("optimal", references, frames, Tracer.none()) == fewest_faults(references, frames)


@given(references_strategy, st.integers(1, 4))
def test_page_replacement_columns_hold_the_page_referenced(references, frames):
    trace = events(page_replacement.simulate, "LRU", references, frames)
    rows = gantt_rows(trace, "LRU")
    for now, page in enumerate(references):
        column = [row[now] for row in rows if row[now] is not None]
        assert page in column
        assert len(column) == len(set(column)) == min(frames, len(set(references[: now + 1])))


def test_beladys_anomaly():
    references = [1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5]
    assert page_replacement.simulate("FIFO", references, 3, Tracer.none()) == 9
    assert page_replacement.simulate("FIFO", references, 4, Tracer.none()) == 10


# -- clock -----------------------------------------------------------------------------


def second_chance(references: list[int], frames: int) -> tuple[int, set]:
    """Clock written as second chance: a FIFO queue where a page with its bit set goes to the
    back, bit cleared, instead of leaving."""
    queue: deque[list] = deque()  # [page, bit]
    faults = 0
    for page in references:
        entry = next((entry for entry in queue if entry[0] == page), None)
        if entry is not None:
            entry[1] = 1
            continue
        faults += 1
        if len(queue) == frames:
            while queue[0][1]:
                queue[0][1] = 0
                queue.rotate(-1)
            queue.popleft()
        queue.append([page, 1])
    return faults, {page for page, _ in queue}


@given(references_strategy, st.integers(1, 5))
def test_clock_matches_second_chance(references, frames):
    out = io.StringIO()
    faults = clock_page_replacement.clock(references, frames, Tracer(out))
    expected, final = second_chance(references, frames)
    assert faults == expected
    trace = [json.loads(line) for line in out.getvalue().splitlines()]
    pages = {}
    for event in trace:
        if event["op"] == "array.set" and event["id"] == "frames":
            pages[event["i"]] = event["value"]
    assert set(pages.values()) == final
    assert clock_page_replacement.lru_faults(references, frames) == lru_faults(references, frames)


# -- free-list allocation --------------------------------------------------------------


def holes(used: list[bool]) -> list[list[int]]:
    """[address, size] of every maximal run of free units."""
    runs = []
    for address, taken in enumerate(used):
        if taken:
            continue
        if runs and runs[-1][0] + runs[-1][1] == address:
            runs[-1][1] += 1
        else:
            runs.append([address, 1])
    return runs


def choose(runs: list[list[int]], size: int, fit: str) -> int:
    fitting = [run for run in runs if run[1] >= size]
    if not fitting:
        return -1
    if fit == "first":
        return fitting[0][0]
    if fit == "best":
        return min(fitting, key=lambda run: (run[1], run[0]))[0]
    return min(fitting, key=lambda run: (-run[1], run[0]))[0]


requests_strategy = st.lists(st.tuples(st.booleans(), st.integers(1, 10), st.integers(0, 30)), max_size=30)


@given(st.integers(8, 40), st.sampled_from(["first", "best", "worst"]), requests_strategy)
def test_allocator_matches_a_bitmap(size, fit, requests):
    allocator = FreeListAllocator(Tracer.none(), size, fit)
    used = [False] * size
    blocks = {}
    for k, (is_malloc, amount, pick) in enumerate(requests):
        if is_malloc or not blocks:
            address = allocator.malloc(f"R{k}", amount)
            assert address == choose(holes(used), amount, fit)
            if address >= 0:
                blocks[f"R{k}"] = (address, amount)
                for unit in range(address, address + amount):
                    used[unit] = True
        else:
            name = sorted(blocks)[pick % len(blocks)]
            address, amount = blocks.pop(name)
            allocator.free(name)
            for unit in range(address, address + amount):
                used[unit] = False
        # Coalescing keeps the free list equal to the maximal free runs, in address order.
        assert allocator.free_blocks() == holes(used)
        # Each block's header holds its size and the units inside a block hold nothing.
        headers = {address: amount for address, amount in holes(used)}
        headers.update(dict(blocks.values()))
        assert allocator.memory.to_list() == [headers.get(unit, 0) for unit in range(size)]


def test_allocation_can_fail_with_enough_free_space():
    allocator = FreeListAllocator(Tracer.none(), 24, "first")
    for name in "ABCDEFGH":
        allocator.malloc(name, 3)
    for name in "ACEG":
        allocator.free(name)
    assert allocator.total_free() == 12 and allocator.largest_free() == 3
    assert allocator.malloc("I", 6) == -1
    allocator.free("B")
    assert allocator.malloc("J", 6) == 0
