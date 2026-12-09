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
