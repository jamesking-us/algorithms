from algoviz import Prng, Tracer
from topics.systems.reference_counting import Heap, execute

from . import generator

LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"


def letter_names(count: int) -> list[str]:
    """A, B, ..., Z, then AA, AB, ..."""
    return [LETTERS[k] if k < 26 else LETTERS[k // 26 - 1] + LETTERS[k % 26] for k in range(count)]


@generator("systems/mark-and-sweep")
def object_graph(prng: Prng) -> dict:
    """One to three roots and one to twelve objects, each object pointing to up to three others
    (itself included), so that there are cycles, shared objects and unreachable ones."""
    roots = 1 + prng.next_int(3)
    count = 1 + prng.next_int(12)
    nodes = [{"label": f"r{k}", "x": 0.06, "y": round((k + 1) / (roots + 1), 3)} for k in range(roots)]
    for k, name in enumerate(letter_names(count)):
        nodes.append({"label": name, "x": round(0.26 + (k % 5) * 0.17, 3), "y": round(0.2 + (k // 5) * 0.3, 3)})
    edges = []
    for root in range(roots):
        for _ in range(prng.next_int(3)):
            target = roots + prng.next_int(count)
            if [root, target] not in edges:
                edges.append([root, target])
    for obj in range(roots, roots + count):
        for _ in range(prng.next_int(4)):
            target = roots + prng.next_int(count)
            if [obj, target] not in edges:
                edges.append([obj, target])
    return {"roots": roots, "heap": {"directed": True, "nodes": nodes, "edges": edges}}


@generator("systems/copying-collector")
def semispace(prng: Prng) -> dict:
    """One to ten objects of zero to three fields, each field null or pointing to any object, and
    one to three roots, now and then null."""
    count = 1 + prng.next_int(10)
    names = letter_names(count)
    objects = []
    for name in names:
        fields = []
        for _ in range(prng.next_int(4)):
            fields.append(None if prng.next_int(4) == 0 else names[prng.next_int(count)])
        objects.append([name, fields])
    roots = [None if prng.next_int(6) == 0 else names[prng.next_int(count)] for _ in range(1 + prng.next_int(3))]
    return {"objects": objects, "roots": roots}


@generator("systems/reference-counting")
def refcount_program(prng: Prng) -> dict:
    """Up to 24 steps on three variables: allocations, copies, drops and strong or weak stores
    between live objects. The program is replayed untraced as it is generated, so that every step
    names only objects that are still allocated."""
    heap = Heap(Tracer.none())
    variables = ["x", "y", "z"]
    program: list[list] = []
    made = 0
    for _ in range(1 + prng.next_int(24)):
        live = [heap.name[obj.id] for obj in heap.live]
        choice = prng.next_int(6)
        if choice == 0 or not live:
            step = ["new", variables[prng.next_int(3)], letter_names(made + 1)[made]]
            made += 1
        elif choice == 1:
            step = ["new_field", live[prng.next_int(len(live))], "fg"[prng.next_int(2)], letter_names(made + 1)[made]]
            made += 1
        elif choice == 2:
            step = ["copy", variables[prng.next_int(3)], variables[prng.next_int(3)]]
        elif choice == 3:
            step = ["drop", variables[prng.next_int(3)]]
        else:
            holder = live[prng.next_int(len(live))]
            target = None if prng.next_int(5) == 0 else live[prng.next_int(len(live))]
            weak = choice == 5
            step = ["weak" if weak else "store", holder, "w" if weak else "fg"[prng.next_int(2)], target]
        execute(heap, step)
        program.append(step)
    return {"program": program}


@generator("systems/tri-colour-marking")
def incremental_heap(prng: Prng) -> dict:
    """Two to ten objects with left and right fields, one or two roots, any of the three barriers,
    and up to ten steps mixing increments of marking with writes. A write's holder and target are
    reachable when it runs, as they would be in a real program."""
    count = 2 + prng.next_int(9)
    names = letter_names(count)
    initial = []
    for name in names:
        for field in ("left", "right"):
            if prng.next_int(3) > 0:
                initial.append([name, field, names[prng.next_int(count)]])
    roots = [["x", names[0]]]
    if prng.next_int(2) == 0:
        roots.append(["y", names[prng.next_int(count)]])
    fields = {(holder, field): target for holder, field, target in initial}
    steps: list[list] = []
    for _ in range(prng.next_int(11)):
        if prng.next_int(2) == 0:
            steps.append(["mark", 1 + prng.next_int(3)])
            continue
        reachable: list[str] = []
        pending = [target for _, target in roots]
        while pending:
            name = pending.pop()
            if name in reachable:
                continue
            reachable.append(name)
            for field in ("left", "right"):
                if (name, field) in fields:
                    pending.append(fields[(name, field)])
        reachable.sort()
        holder = reachable[prng.next_int(len(reachable))]
        field = ("left", "right")[prng.next_int(2)]
        target = None if prng.next_int(4) == 0 else reachable[prng.next_int(len(reachable))]
        steps.append(["write", holder, field, target])
        if target is None:
            fields.pop((holder, field), None)
        else:
            fields[(holder, field)] = target
    barrier = ("none", "insertion", "deletion")[prng.next_int(3)]
    return {"objects": names, "fields": initial, "roots": roots, "barrier": barrier, "steps": steps}


@generator("systems/lsm-tree")
def lsm_workload(prng: Prng) -> dict:
    """Up to 30 puts, deletes and gets of keys 1 to 15, on a memtable of two to four entries, one or
    two runs in level 0 and four to eight entries in level 1, so that flushes, compactions and
    tombstones all happen."""
    operations: list[list] = []
    for _ in range(1 + prng.next_int(30)):
        kind = prng.next_int(6)
        key = 1 + prng.next_int(15)
        if kind < 3:
            operations.append(["put", key, 10 + prng.next_int(90)])
        elif kind == 3:
            operations.append(["delete", key])
        else:
            operations.append(["get", key])
    return {
        "memtable": 2 + prng.next_int(3),
        "level0_runs": 1 + prng.next_int(2),
        "level1_size": 4 + prng.next_int(5),
        "operations": operations,
    }


@generator("systems/rendezvous-hashing")
def rendezvous_cluster(prng: Prng) -> dict:
    """Two to five servers, at least one of them up, one to ten keys, and up to five joins,
    leaves and lookups in any order."""
    servers = letter_names(2 + prng.next_int(4))
    up = [name for name in servers if prng.next_int(3) > 0] or [servers[0]]
    words = ["cat", "dog", "owl", "fox", "elk", "bee", "ant", "emu", "yak", "gnu", "hen", "ram"]
    prng.shuffle(words)
    keys = words[: 1 + prng.next_int(10)]
    operations = []
    for _ in range(prng.next_int(6)):
        kind = prng.next_int(3)
        if kind == 2:
            operations.append(["lookup", keys[prng.next_int(len(keys))]])
        else:
            operations.append(["leave" if kind == 0 else "join", servers[prng.next_int(len(servers))]])
    return {"servers": servers, "up": up, "keys": keys, "operations": operations}
