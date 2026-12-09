from algoviz import Prng

from . import generator


@generator("linear/singly-linked-list")
def list_operations(prng: Prng) -> dict:
    """A random mix of operations on small values, so finds and removals often hit."""
    names = ["push_back", "push_back", "push_front", "find", "insert_after", "remove", "reverse"]
    operations = []
    for _ in range(prng.next_int(14)):
        name = names[prng.next_int(len(names))]
        if name == "reverse":
            operations.append([name])
        elif name == "insert_after":
            operations.append([name, prng.next_int(8), prng.next_int(8)])
        else:
            operations.append([name, prng.next_int(8)])
    return {"operations": operations}


@generator("linear/doubly-linked-list")
def doubly_linked_list_operations(prng: Prng) -> dict:
    """Pushes, pops and edits on small values, so inserts and removals often hit and the list empties."""
    names = ["push_back", "push_back", "push_front", "pop_front", "pop_back", "insert_after", "remove"]
    operations = []
    for _ in range(prng.next_int(14)):
        name = names[prng.next_int(len(names))]
        if name in ("pop_front", "pop_back"):
            operations.append([name])
        elif name == "insert_after":
            operations.append([name, prng.next_int(8), prng.next_int(8)])
        else:
            operations.append([name, prng.next_int(8)])
    return {"operations": operations}


@generator("linear/queue")
def queue_operations(prng: Prng) -> dict:
    """Enqueues slightly ahead of dequeues, so the queue grows but still runs empty now and then."""
    names = ["enqueue", "enqueue", "enqueue", "dequeue", "dequeue", "peek"]
    operations = []
    for _ in range(prng.next_int(14)):
        name = names[prng.next_int(len(names))]
        operations.append([name, prng.next_int(20)] if name == "enqueue" else [name])
    return {"operations": operations}


@generator("linear/stack")
def stack_operations(prng: Prng) -> dict:
    """A small capacity, so pushes are often refused, and enough pops to run it empty."""
    capacity = 1 + prng.next_int(4)
    names = ["push", "push", "push", "pop", "pop", "peek"]
    operations = []
    for _ in range(prng.next_int(16)):
        name = names[prng.next_int(len(names))]
        operations.append([name, prng.next_int(20)] if name == "push" else [name])
    return {"capacity": capacity, "operations": operations}


@generator("linear/circular-buffer")
def circular_buffer_operations(prng: Prng) -> dict:
    """A small ring and enough operations to wrap around it, fill it and drain it."""
    capacity = 1 + prng.next_int(4)
    names = ["enqueue", "enqueue", "enqueue", "dequeue", "dequeue"]
    operations = []
    for _ in range(prng.next_int(18)):
        name = names[prng.next_int(len(names))]
        operations.append([name, prng.next_int(20)] if name == "enqueue" else [name])
    return {"capacity": capacity, "operations": operations}


@generator("linear/deque")
def deque_operations(prng: Prng) -> dict:
    """Pushes and pops at both ends of a small ring, so both ends wrap and it fills and drains."""
    capacity = 1 + prng.next_int(4)
    names = ["push_front", "push_back", "push_front", "push_back", "pop_front", "pop_back", "pop_back"]
    operations = []
    for _ in range(prng.next_int(18)):
        name = names[prng.next_int(len(names))]
        operations.append([name, prng.next_int(20)] if name.startswith("push") else [name])
    return {"capacity": capacity, "operations": operations}


@generator("linear/static-array")
def static_array_operations(prng: Prng) -> dict:
    """A partly filled small array; indices run from -1 to the capacity, so some are out of range."""
    capacity = 1 + prng.next_int(6)
    values = [prng.next_int(20) for _ in range(prng.next_int(capacity + 1))]
    names = ["get", "insert", "insert", "remove"]
    operations = []
    for _ in range(prng.next_int(10)):
        name = names[prng.next_int(len(names))]
        index = prng.next_int(capacity + 2) - 1
        operations.append([name, index, prng.next_int(20)] if name == "insert" else [name, index])
    return {"capacity": capacity, "values": values, "operations": operations}

@generator("linear/lru-cache")
def cache_operations(prng: Prng) -> dict:
    """Gets and puts on a few keys in a small cache, so hits, updates, collisions and evictions occur."""
    operations = []
    for _ in range(prng.next_int(20)):
        if prng.next_int(3) == 0:
            operations.append(["get", prng.next_int(8)])
        else:
            operations.append(["put", prng.next_int(8), prng.next_int(100)])
    return {"capacity": 1 + prng.next_int(4), "buckets": 1 + prng.next_int(6), "operations": operations}


@generator("linear/dynamic-array")
def dynamic_array_operations(prng: Prng) -> dict:
    """Appends, pops and reads on a small block that grows by a factor or by a fixed step, and may shrink."""
    by_factor = prng.next_int(3) > 0
    names = ["append", "append", "append", "pop", "pop", "get"]
    operations = []
    for _ in range(prng.next_int(24)):
        name = names[prng.next_int(len(names))]
        if name == "append":
            operations.append([name, prng.next_int(20)])
        elif name == "get":
            operations.append([name, prng.next_int(10)])
        else:
            operations.append([name])
    return {
        "capacity": 1 + prng.next_int(4),
        "factor": 2 + prng.next_int(2) if by_factor else 0,
        "add": 0 if by_factor else 1 + prng.next_int(3),
        "shrink_at": [0, 2, 4][prng.next_int(3)],
        "operations": operations,
    }


@generator("linear/circular-linked-list")
def ring_operations(prng: Prng) -> dict:
    """A short ring, sometimes empty, with pushes, rotations and pops, and sometimes a Josephus count at the end."""
    values = [prng.next_int(20) for _ in range(prng.next_int(7))]
    names = ["push_front", "push_back", "push_back", "rotate", "rotate", "pop_front"]
    operations = []
    for _ in range(prng.next_int(8)):
        name = names[prng.next_int(len(names))]
        operations.append([name, prng.next_int(20)] if name.startswith("push") else [name])
    if prng.next_int(2) == 0:
        operations.append(["josephus", 1 + prng.next_int(4)])
    return {"values": values, "operations": operations}


@generator("linear/skip-list")
def skip_list_operations(prng: Prng) -> dict:
    """Inserts, searches and removals of small keys, so repeats and misses are common, with any seed."""
    names = ["insert", "insert", "insert", "contains", "remove"]
    operations = [[names[prng.next_int(len(names))], prng.next_int(24)] for _ in range(prng.next_int(18))]
    return {"seed": prng.next_int(1_000_000), "max_height": 1 + prng.next_int(4), "operations": operations}
