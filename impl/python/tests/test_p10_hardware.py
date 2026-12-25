"""A CPU cache, array and list layouts in memory, MESI coherence, Tomasulo's algorithm, spinlocks and
read-copy-update, generational collection, a PID controller and the power of two choices, each checked
against an independent model or against the properties that define it."""

import io
import json
import math
from collections import OrderedDict
from pathlib import Path

from hypothesis import assume, given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p10_hardware import (
    balls_and_bins,
    cache_accesses,
    coherence_program,
    controller_gains,
    heap_program,
    lock_schedule,
    memory_layout,
    sequential_values,
    tomasulo_program,
)
from topics.systems import (
    cache_simulator,
    generational_gc,
    memory_locality,
    mesi_coherence,
    pid_controller,
    power_of_two_choices,
    spinlocks_and_rcu,
    tomasulo,
)

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
seeds = st.integers(0, 2**32 - 1)


def recorded(module, script: dict) -> list[dict]:
    out = io.StringIO()
    module.run(json.loads(json.dumps(script)), Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def final_cells(events: list[dict], table: str) -> dict[tuple[int, int], object]:
    cells = {}
    for event in events:
        if event["op"] == "grid.set" and event["id"] == table:
            cells[(event["r"], event["c"])] = event["value"]
    return cells


# -- CPU cache ------------------------------------------------------------------------------


def lru_hits(addresses: list[int], lines: int, ways: int, block: int) -> list[bool]:
    """A reference cache: one ordered dictionary per set, least recently used first."""
    sets = [OrderedDict() for _ in range(lines // ways)]
    hits = []
    for address in addresses:
        number = address // block
        lines_of_set = sets[number % len(sets)]
        if number in lines_of_set:
            lines_of_set.move_to_end(number)
            hits.append(True)
        else:
            if len(lines_of_set) == ways:
                lines_of_set.popitem(last=False)
            lines_of_set[number] = True
            hits.append(False)
    return hits


@given(seeds)
@settings(deadline=None)
def test_cache_hits_agree_with_an_lru_reference(seed):
    script = cache_accesses(Prng(seed))
    ways = 1
    while ways <= script["lines"]:
        cache = cache_simulator.Cache(script["lines"], ways, script["block"])
        hits = [cache.access(address, now)[0] for now, address in enumerate(script["addresses"])]
        assert hits == lru_hits(script["addresses"], script["lines"], ways, script["block"])
        ways *= 2


@given(seeds)
@settings(deadline=None)
def test_cache_misses_are_classified_as_the_three_cs_define_them(seed):
    script = cache_accesses(Prng(seed))
    cells = final_cells(recorded(cache_simulator, script), "misses")
    rows = 1 + round(math.log2(script["lines"]))
    blocks = len({address // script["block"] for address in script["addresses"]})
    full = lru_hits(script["addresses"], script["lines"], script["lines"], script["block"])
    for row in range(rows):
        counts = [cells[(row, column)] for column in range(4)]
        assert sum(counts) == len(script["addresses"])
        assert counts[cache_simulator.COMPULSORY] == blocks
    # The fully associative cache is the yardstick: it has no conflict misses, and its capacity misses
    # are its misses on blocks seen before.
    assert cells[(rows - 1, cache_simulator.CONFLICT)] == 0
    assert cells[(rows - 1, cache_simulator.CAPACITY)] == full.count(False) - blocks


# -- Array against linked list in memory ----------------------------------------------------


def walks_of(events: list[dict]) -> list[dict]:
    """The addresses, misses and sum of each walk, read off the trace. A walk starts when reads is set to 0."""
    spans = next(e["row_labels"] for e in events if e["op"] == "grid.new" and e["id"] == "memory")
    walks: list[dict] = []
    for event in events:
        if event["op"] == "var" and event["name"] == "reads" and event["value"] == 0:
            walks.append({"addresses": []})
        elif event["op"] == "var":
            walks[-1][event["name"]] = event["value"]
        elif event["op"] == "grid.get":
            walks[-1]["addresses"].append(int(spans[event["r"]].split("-")[0]) + event["c"])
    return walks


def check_layout(script: dict) -> list[int]:
    """Both walks against the reference cache. Returns the misses of the array and of the list."""
    events = recorded(memory_locality, script)
    array, linked = walks_of(events)
    assert array["addresses"] == list(range(len(script["values"])))
    assert linked["addresses"] == [node + k for node in script["nodes"] for k in range(2)]
    misses = []
    for walk in (array, linked):
        hits = lru_hits(walk["addresses"], script["lines"], script["lines"], script["line"])
        assert walk["sum"] == sum(script["values"])
        assert (walk["reads"], walk["hits"], walk["misses"]) == (len(hits), hits.count(True), hits.count(False))
        misses.append(hits.count(False))
    ends = {e["series"]: (e["x"], e["y"]) for e in events if e["op"] == "plot.add"}
    assert ends == {"array": (len(script["values"]), misses[0]), "linked list": (len(script["values"]), misses[1])}
    return misses


@given(seeds)
@settings(deadline=None)
def test_both_walks_miss_as_a_reference_cache_does(seed):
    script = memory_layout(Prng(seed))
    misses = check_layout(script)
    assert misses[0] == -(-len(script["values"]) // script["line"])  # one per line of the array


def test_layout_inputs_show_what_their_titles_say():
    expected = {"scattered": [2, 8], "in-order": [2, 4], "longer-line": [1, 8], "bigger-nodes": [2, 8]}
    for name, misses in expected.items():
        script = json.loads((CATALOG / "systems/memory-locality/inputs" / f"{name}.json").read_text())
        assert check_layout(script) == misses


# -- MESI ------------------------------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_mesi_keeps_one_writer_or_many_readers_and_reads_see_the_last_write(seed):
    script = coherence_program(Prng(seed))
    words = script["words"]
    bus = mesi_coherence.Bus(script["cores"], script["slots"], script["lines"], words, Tracer.none())
    latest = [0] * (script["lines"] * words)  # memory as one processor running every op in order sees it
    for op in script["ops"]:
        core, address = op[0], op[2]
        line, word = address // words, address % words
        if op[1] == "read":
            bus.read(core, address, words)
        else:
            bus.write(core, address, words, op[3])
            latest[address] = op[3]
        entry = bus.caches[core][line % script["slots"]]
        assert entry.line == line and entry.state != "I"
        assert entry.data[word] == latest[address]
        for each in range(script["lines"]):
            states = [cache[each % script["slots"]].state for cache in bus.caches
                      if cache[each % script["slots"]].line == each]
            valid = [state for state in states if state != "I"]
            if "M" in valid or "E" in valid:
                assert len(valid) == 1
            # Every valid copy holds the current words; memory does too unless a copy is modified.
            for cache in bus.caches:
                entry = cache[each % script["slots"]]
                if entry.line == each and entry.state != "I":
                    assert entry.data == latest[each * words:(each + 1) * words]
            if "M" not in valid:
                assert bus.memory[each] == latest[each * words:(each + 1) * words]


def test_false_sharing_bounces_the_line_and_separate_lines_do_not():
    shared = mesi_coherence.Bus(2, 2, 2, 2, Tracer.none())
    apart = mesi_coherence.Bus(2, 2, 2, 2, Tracer.none())
    for value in range(1, 7):
        shared.write(0, 0, 2, value)
        shared.write(1, 1, 2, value)
        apart.write(0, 0, 2, value)
        apart.write(1, 2, 2, value)
    assert sum(shared.count) == 12 + 11  # a read-exclusive for every write, a write-back for all but the first
    assert sum(apart.count) == 2


# -- Tomasulo --------------------------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_tomasulo_computes_what_running_in_order_computes(seed):
    script = tomasulo_program(Prng(seed))
    machine = tomasulo.Machine(script["program"], script["registers"], script["adders"], script["multipliers"],
                               Tracer.none())
    cycles = machine.run()
    expected = list(script["registers"])
    for (op, dest, _, _), value in zip(script["program"], sequential_values(script["registers"], script["program"])):
        expected[int(dest[1:])] = value
    assert machine.value == expected
    assert all(status == "" for status in machine.status)
    assert cycles >= max(tomasulo.LATENCY[op[0]] for op in script["program"]) + 2


@given(seeds)
@settings(deadline=None)
def test_tomasulo_issues_in_order_and_writes_one_result_a_cycle(seed):
    script = tomasulo_program(Prng(seed))
    cells = final_cells(recorded(tomasulo, script), "instructions")
    n = len(script["program"])
    issue = [cells[(i, tomasulo.ISSUE)] for i in range(n)]
    write = [cells[(i, tomasulo.WRITE)] for i in range(n)]
    assert issue == sorted(issue) and len(set(issue)) == n
    assert len(set(write)) == n
    for i, (op, dest, left, right) in enumerate(script["program"]):
        assert write[i] >= issue[i] + tomasulo.LATENCY[op] + 1
        for j in range(i):  # a true dependence: the result must be written before it is used
            if script["program"][j][1] in (left, right) and all(
                    script["program"][k][1] != script["program"][j][1] for k in range(j + 1, i)):
                assert write[i] >= write[j] + tomasulo.LATENCY[op] + 1


# -- Spinlocks and RCU -----------------------------------------------------------------------


class Watched:
    """Runs a machine one step at a time and records who is in the critical section."""

    def __init__(self, script: dict) -> None:
        t = Tracer.none()
        if script["mechanism"] == "rcu":
            self.machine = spinlocks_and_rcu.Rcu(script, t)
        else:
            self.machine = spinlocks_and_rcu.Lock(script, t)
        self.entries: list[int] = []  # threads in the order they entered the critical section
        step = self.machine.step

        def watched(i: int) -> None:
            before = self.machine.threads[i].phase
            step(i)
            if before != "critical" and self.machine.threads[i].phase == "critical":
                self.entries.append(i)
            inside = [k for k, thread in enumerate(self.machine.threads) if thread.phase in ("critical", "release")]
            if script["mechanism"] != "rcu":
                assert len(inside) <= 1, "two threads hold the lock"

        self.machine.step = watched


@given(seeds)
@settings(deadline=None)
def test_locks_exclude_each_other_and_every_thread_finishes(seed):
    script = lock_schedule(Prng(seed))
    assume(script["mechanism"] != "rcu")
    watched = Watched(script)
    watched.machine.simulate(script["schedule"])
    assert watched.machine.finished()
    assert all(thread.done == script["rounds"] for thread in watched.machine.threads)
    if script["mechanism"] == "ticket":
        # First come, first served: the lock goes in the order the tickets were taken.
        tickets = []
        lock = spinlocks_and_rcu.Lock(script, Tracer.none())
        take = lock.ticket

        def recording_ticket(i: int) -> None:
            if lock.threads[i].phase == "start":
                tickets.append(i)
            take(i)

        lock.ticket = recording_ticket
        order = []
        step = lock.step

        def recording_step(i: int) -> None:
            before = lock.threads[i].phase
            step(i)
            if before != "critical" and lock.threads[i].phase == "critical":
                order.append(i)

        lock.step = recording_step
        lock.simulate(script["schedule"])
        assert order == tickets


@given(seeds)
@settings(deadline=None)
def test_mcs_hands_the_lock_on_in_the_order_threads_joined_the_queue(seed):
    script = lock_schedule(Prng(seed))
    script["mechanism"] = "mcs"
    lock = spinlocks_and_rcu.Lock(script, Tracer.none())
    joined, entered = [], []
    step = lock.step

    def recording_step(i: int) -> None:
        before = lock.threads[i].phase
        step(i)
        if before == "start":
            joined.append(i)
        if before != "critical" and lock.threads[i].phase == "critical":
            entered.append(i)

    lock.step = recording_step
    lock.simulate(script["schedule"])
    assert entered == joined
    assert lock.tail is None


@given(seeds, st.booleans())
@settings(deadline=None)
def test_rcu_frees_a_version_only_after_its_readers_leave_unless_the_grace_period_is_skipped(seed, grace):
    script = lock_schedule(Prng(seed))
    script["mechanism"] = "rcu"
    script["grace"] = grace
    rcu = spinlocks_and_rcu.Rcu(script, Tracer.none())
    unsafe = []
    step = rcu.step

    def checked(i: int) -> None:
        step(i)
        for k in range(1, len(rcu.threads)):
            thread = rcu.threads[k]
            if thread.phase in ("reading", "leaving") and thread.node.id in rcu.freed:
                unsafe.append(k)
            if thread.phase == "reading" and rcu.reading[k]:
                assert thread.node.id <= rcu.current.id  # nobody sees a version not yet published

    rcu.step = checked
    rcu.simulate(script["schedule"])
    assert rcu.finished()
    if grace:
        assert unsafe == []


# -- Generational collection ---------------------------------------------------------------


def reachable(heap: generational_gc.Heap) -> set[int]:
    """Everything the roots and the old generation lead to, through any pointers: what a minor collection
    must keep. (A minor collection takes every old object to be alive.)"""
    stack = [generational_gc.ROOTS] + [node for node in range(1, len(heap.names)) if heap.where[node] == "old"]
    found = set(stack)
    while stack:
        node = stack.pop()
        for target in heap.refs[node]:
            if target not in found:
                found.add(target)
                stack.append(target)
    return found


@given(seeds)
@settings(deadline=None)
def test_with_the_barrier_no_reachable_object_is_ever_freed(seed):
    script = heap_program(Prng(seed))
    script["barrier"] = True
    heap = generational_gc.Heap(script["nursery"], True, Tracer.none())
    minor = heap.minor
    ages: dict[int, int] = {}

    def checked() -> None:
        live = reachable(heap)
        young_before = [node for node in range(1, len(heap.names)) if heap.young_object(node)]
        minor()
        for node in young_before:
            if node in live:
                assert heap.where[node] != "freed"
                ages[node] = ages.get(node, 0) + 1
                # Promoted exactly when it has survived two collections.
                assert (heap.where[node] == "old") == (ages[node] == 2)
            else:
                assert heap.where[node] == "freed"
        for node in range(1, len(heap.names)):  # every old-to-young pointer is remembered
            if heap.where[node] == "old" and any(heap.young_object(target) for target in heap.refs[node]):
                assert node in heap.recorded

    heap.minor = checked
    for op in script["ops"]:
        if op[0] == "new":
            heap.allocate(op[1])
        elif op[0] == "minor":
            heap.minor()
        else:
            source = generational_gc.ROOTS if op[0] in ("root", "drop") else heap.number[op[1]]
            target = heap.number[op[-1]]
            if heap.where[source] == "freed" or heap.where[target] == "freed":
                continue
            if op[0] in ("root", "link"):
                heap.link(source, target)
            else:
                heap.unlink(source, target)


def test_without_the_barrier_a_young_object_held_only_by_an_old_one_is_freed():
    script = {"nursery": 4, "barrier": False,
              "ops": [["new", "O"], ["root", "O"], ["minor"], ["minor"], ["new", "Y"], ["link", "O", "Y"], ["minor"]]}
    events = recorded(generational_gc, script)
    assert any(event["op"] == "graph.edge" and event["state"] == "rejected" for event in events)
    script["barrier"] = True
    events = recorded(generational_gc, script)
    assert not any(event["op"] == "graph.edge" for event in events)


# -- PID controller --------------------------------------------------------------------------


@given(st.integers(1, 10), st.integers(5, 30))
@settings(deadline=None)
def test_proportional_control_settles_where_the_steady_state_equation_says(tenths_of_gain, target):
    """With P alone the room settles where heater = room = kp * (target - room), so the reading tends
    to target * kp / (1 + kp). With kp at most 1 the loop is stable despite the delay."""
    kp = tenths_of_gain / 10
    readings, _ = pid_controller.control({"kp": kp, "ki": 0, "kd": 0, "target": target, "ticks": 400}, Tracer.none())
    assert abs(readings[-1] - target * kp / (1 + kp)) < 1e-6


@given(seeds)
@settings(deadline=None)
def test_heater_stays_within_its_limits_and_the_terms_add_up(seed):
    script = controller_gains(Prng(seed))
    readings, outputs = pid_controller.control(script, Tracer.none())
    assert len(readings) == script["ticks"]
    errors = [script["target"] - reading for reading in readings]
    for tick, output in enumerate(outputs):
        assert output >= 0
        if "cap" in script:
            assert output <= script["cap"]
        p = script["kp"] * errors[tick]
        integral = script["ki"] * sum(errors[:tick + 1])
        d = 0.0 if tick == 0 else script["kd"] * (errors[tick] - errors[tick - 1])
        unlimited = p + integral + d
        limited = max(0.0, min(unlimited, script.get("cap", math.inf)))
        assert abs(output - limited) < 1e-6 * (1 + abs(unlimited))


def test_the_window_makes_the_integral_wind_up_and_the_room_overshoot():
    script = json.loads((CATALOG / "systems/pid-controller/inputs/windup.json").read_text())
    readings, _ = pid_controller.control(script, Tracer.none())
    calm = dict(script)
    del calm["cold"]
    without, _ = pid_controller.control(calm, Tracer.none())
    assert max(readings) > max(without) + 5


# -- Power of two choices --------------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_every_ball_lands_once_and_fresh_least_loaded_is_perfectly_even(seed):
    script = balls_and_bins(Prng(seed))
    loads = power_of_two_choices.balance(script, Tracer.none())
    even = -(-script["balls"] // script["bins"])
    for strategy in loads:
        assert sum(strategy) == script["balls"]
        assert max(strategy) >= even
    if script["stale"] == 1:
        assert max(loads[2]) == even
    else:  # on stale loads every ball of a batch goes to the same bin
        assert max(loads[2]) >= min(script["stale"], script["balls"])


@given(seeds)
@settings(deadline=None)
def test_two_choices_takes_the_less_loaded_of_its_two_bins(seed):
    script = balls_and_bins(Prng(seed))
    script["stale"] = 1
    events = recorded(power_of_two_choices, script)
    loads = [0] * script["bins"]
    first = second = -1
    for event in events:
        if event["op"] == "array.pointer" and event["id"] == "two choices":
            if event["name"] == "first":
                first = event["i"]
            else:
                second = event["i"]
        if event["op"] == "array.set" and event["id"] == "two choices":
            chosen = event["i"]
            assert first != second and chosen in (first, second)
            other = second if chosen == first else first
            assert loads[chosen] <= loads[other]
            if loads[chosen] == loads[other]:
                assert chosen == first
            loads[chosen] = event["value"]
