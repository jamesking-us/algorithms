"""Mark and sweep, the copying collector, reference counting, tri-colour marking, the LSM tree and
rendezvous hashing, each checked against an independent model or the invariant that defines it."""

import io
import json

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing import GENERATORS
from topics.systems import mark_and_sweep, reference_counting, rendezvous_hashing
from topics.systems.copying_collector import NULL, Cheney
from topics.systems.lsm_tree import LsmTree
from topics.systems.reference_counting import Heap
from topics.systems.tri_colour_marking import Collector


def events(run, *args) -> list[dict]:
    """Run a topic with a recording tracer and return its events."""
    out = io.StringIO()
    run(*args, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def generated(topic: str, seed: int) -> dict:
    """An input from the topic's fuzz generator, as the fuzz tool would write it."""
    return json.loads(json.dumps(GENERATORS[topic](Prng(seed))))


def reachable_from(starts: list, edges: dict) -> set:
    """Everything reachable from `starts` over `edges` (node -> list of nodes)."""
    seen = set()
    pending = list(starts)
    while pending:
        node = pending.pop()
        if node in seen:
            continue
        seen.add(node)
        pending.extend(edges.get(node, []))
    return seen


seeds = st.integers(min_value=0, max_value=2**32)


# -- mark and sweep ----------------------------------------------------------------------


@settings(max_examples=150, deadline=None)
@given(seeds)
def test_mark_and_sweep_frees_exactly_the_unreachable(seed):
    data = generated("systems/mark-and-sweep", seed)
    roots = data["roots"]
    n = len(data["heap"]["nodes"])
    edges: dict[int, list[int]] = {}
    for u, v in data["heap"]["edges"]:
        edges.setdefault(u, []).append(v)
    live = reachable_from(list(range(roots)), edges) - set(range(roots))
    expected = [obj for obj in range(roots, n) if obj not in live]

    t = Tracer.none()
    heap = t.graph("heap", data["heap"])
    assert mark_and_sweep.collect(heap, roots, t) == expected

    trace = events(mark_and_sweep.run, data)
    pushed = [e["value"] for e in trace if e["op"] == "seq.push_back" and e["id"] == "mark stack"]
    assert sorted(pushed) == sorted(live)  # every live object is marked, and only once


# -- copying collector -------------------------------------------------------------------


def decode(space: list[int], roots: list[int]) -> tuple[list[int], dict[int, list[int]]]:
    """The objects reachable from the roots in a space, as address -> field addresses."""
    graph: dict[int, list[int]] = {}
    pending = [root for root in roots if root != NULL]
    while pending:
        at = pending.pop()
        if at in graph:
            continue
        graph[at] = space[at + 1 : at + 1 + space[at]]
        pending.extend(p for p in graph[at] if p != NULL)
    return roots, graph


@settings(max_examples=150, deadline=None)
@given(seeds)
def test_copying_collector_copies_the_reachable_graph_breadth_first(seed):
    data = generated("systems/copying-collector", seed)
    heap = Cheney(Tracer.none(), data["objects"], data["roots"])
    old_roots, old = decode(heap.from_space.to_list(), heap.roots.to_list())
    copied = heap.collect()
    new_roots, new = decode(heap.to_space.to_list(), heap.roots.to_list())

    # The same shape: map each old address to the new one by walking both graphs together.
    where: dict[int, int] = {}

    def match(a: int, b: int) -> None:
        if a == NULL or b == NULL:
            assert a == b
            return
        if a in where:
            assert where[a] == b
            return
        where[a] = b
        assert len(old[a]) == len(new[b])
        for x, y in zip(old[a], new[b]):
            match(x, y)

    for a, b in zip(old_roots, new_roots):
        match(a, b)
    assert len(where) == len(old)
    assert copied == sum(1 + len(fields) for fields in old.values())

    # Cheney's order is breadth first from the roots: lay the reachable objects out that way.
    order: list[int] = []
    for root in old_roots:
        if root != NULL and root not in order:
            order.append(root)
    k = 0
    while k < len(order):
        for p in old[order[k]]:
            if p != NULL and p not in order:
                order.append(p)
        k += 1
    address = 0
    for a in order:
        assert where[a] == address
        address += 1 + len(old[a])


# -- reference counting ------------------------------------------------------------------


def reference_counting_model(program: list[list]) -> tuple[dict[str, int], set[str]]:
    """Run the program on plain dictionaries, freeing by repeated search for objects that nothing
    refers to, rather than by counting. Return each live object's count of strong references and
    the live objects that no variable can reach."""
    fields: dict[str, dict[str, tuple[str | None, bool]]] = {}  # object -> field -> (target, weak)
    variables: dict[str, str | None] = {}

    def strong_counts() -> dict[str, int]:
        counts = {name: 0 for name in fields}
        for target in variables.values():
            if target is not None:
                counts[target] += 1
        for holder in fields.values():
            for target, weak in holder.values():
                if target is not None and not weak:
                    counts[target] += 1
        return counts

    def collect() -> None:
        while True:
            dead = [name for name, count in strong_counts().items() if count == 0]
            if not dead:
                return
            for name in dead:
                del fields[name]
            for holder in fields.values():
                for field, (target, weak) in list(holder.items()):
                    if target in dead:
                        holder[field] = (None, weak)

    for step in program:
        op = step[0]
        if op == "new":
            fields[step[2]] = {}
            variables[step[1]] = step[2]
        elif op == "new_field":
            fields[step[3]] = {}
            fields[step[1]][step[2]] = (step[3], False)
        elif op == "copy":
            variables[step[1]] = variables.get(step[2])
        elif op == "drop":
            variables[step[1]] = None
        else:
            fields[step[1]][step[2]] = (step[3], op == "weak")
        collect()
    edges = {name: [t for t, _ in holder.values() if t is not None] for name, holder in fields.items()}
    reached = reachable_from([v for v in variables.values() if v is not None], edges)
    return strong_counts(), set(fields) - reached


def run_program(program: list[list]) -> Heap:
    heap = Heap(Tracer.none())
    for step in program:
        reference_counting.execute(heap, step)
    return heap


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_reference_counting_frees_what_nothing_refers_to(seed):
    program = generated("systems/reference-counting", seed)["program"]
    counts, leaked = reference_counting_model(program)
    heap = run_program(program)
    assert heap.counts() == counts
    assert {heap.name[obj.id] for obj in heap.leaked()} == leaked
    trace = events(reference_counting.run, {"program": program})
    assert trace[-1]["op"] == "var" and trace[-1]["value"] == len(leaked)


def test_reference_counting_cycle_leaks_and_weak_reference_does_not():
    cycle = [["new", "x", "A"], ["new_field", "A", "f", "B"], ["store", "B", "f", "A"], ["drop", "x"]]
    assert reference_counting_model(cycle)[1] == {"A", "B"}
    weak = [["new", "x", "A"], ["new_field", "A", "f", "B"], ["weak", "B", "f", "A"], ["drop", "x"]]
    heap = run_program(weak)
    assert heap.counts() == {} and heap.leaked() == []


# -- tri-colour marking ------------------------------------------------------------------


def run_collector(data: dict) -> tuple[list[str], set[str], set[str]]:
    """Run the incremental collection untraced. Return what it freed, what was unreachable before
    marking began and what is reachable at the end."""
    gc = Collector(Tracer.none(), data["barrier"])
    for name in data["objects"]:
        gc.allocate(name)
    for holder, field, target in data["fields"]:
        gc.link(gc.named[holder], field, gc.named[target])
    for _, target in data["roots"]:
        gc.roots.append(gc.named[target])

    def reachable() -> set[str]:
        seen = gc.reachable()
        return {gc.name[k] for k in range(len(seen)) if seen[k]}

    garbage = set(data["objects"]) - reachable()
    gc.start()
    for step in data["steps"]:
        if step[0] == "mark":
            gc.step(step[1])
        else:
            gc.write(gc.named[step[1]], step[2], None if step[3] is None else gc.named[step[3]])
    live = reachable()
    return gc.finish(), garbage, live


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_tri_colour_marking_with_a_barrier_never_frees_a_live_object(seed):
    data = generated("systems/tri-colour-marking", seed)
    freed, garbage, live = run_collector(data)
    assert garbage <= set(freed)  # garbage when marking began is always found
    if data["barrier"] != "none":
        assert not set(freed) & live
    if not any(step[0] == "write" for step in data["steps"]):
        assert set(freed) == garbage  # with no writes, exactly the garbage goes


def test_tri_colour_marking_without_a_barrier_loses_an_object():
    data = {
        "objects": ["A", "B", "C"],
        "fields": [["A", "left", "B"], ["B", "left", "C"]],
        "roots": [["x", "A"]],
        "barrier": "none",
        "steps": [["mark", 1], ["write", "A", "right", "C"], ["write", "B", "left", None]],
    }
    freed, _, live = run_collector(data)
    assert freed == ["C"] and "C" in live
    for barrier in ("insertion", "deletion"):
        assert run_collector({**data, "barrier": barrier})[0] == []


# -- LSM tree ----------------------------------------------------------------------------


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_lsm_tree_reads_what_a_dictionary_holds(seed):
    data = generated("systems/lsm-tree", seed)
    tree = LsmTree(Tracer.none(), data["memtable"], data["level0_runs"], data["level1_size"])
    model: dict[int, int] = {}
    for step in data["operations"]:
        if step[0] == "put":
            tree.write(step[1], step[2])
            model[step[1]] = step[2]
        elif step[0] == "delete":
            tree.write(step[1], None)
            model.pop(step[1], None)
        else:
            assert tree.get(step[1]) == model.get(step[1])
        for level in tree.levels:
            for run in level:
                keys = [key for key, _ in tree.entries[run]]
                assert keys == sorted(set(keys))  # every run is sorted, one version per key
        assert len(tree.levels[0]) <= data["level0_runs"]
    assert tree.contents() == dict(sorted(model.items()))
    for key in range(1, 16):
        assert tree.get(key) == model.get(key)


# -- rendezvous hashing ------------------------------------------------------------------


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_rendezvous_hashing_gives_each_key_its_highest_scoring_server(seed):
    data = generated("systems/rendezvous-hashing", seed)
    servers = data["servers"]
    up = set(data["up"])

    def best(key: str) -> str:
        return max((s for s in servers if s in up), key=lambda s: (rendezvous_hashing.score(key, s), -servers.index(s)))

    hrw = rendezvous_hashing.Rendezvous(Tracer.none(), servers, data["keys"])
    for name in data["up"]:
        hrw.up[servers.index(name)] = True
    for k in range(len(data["keys"])):
        hrw.place(k)
    assert hrw.owners() == [best(key) for key in data["keys"]]
    for op, what in data["operations"]:
        before = hrw.owners()
        s = servers.index(what) if op != "lookup" else -1
        if op == "leave" and hrw.up[s] and len(up) > 1:
            hrw.leave(s)
            up.discard(what)
            # Only the keys of the server that left move.
            assert all(a == b for a, b in zip(before, hrw.owners()) if a != what)
        elif op == "join" and not hrw.up[s]:
            hrw.join(s)
            up.add(what)
            # A key that moves, moves to the new server.
            assert all(b == what for a, b in zip(before, hrw.owners()) if a != b)
        assert hrw.owners() == [best(key) for key in data["keys"]]
