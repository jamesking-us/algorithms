from algoviz import Prng

from . import generator


@generator("hashing/hash-table-chaining")
def set_operations(prng: Prng) -> dict:
    """Mostly additions over a small range of keys, so collisions, hits and growth all occur."""
    names = ["add", "add", "add", "contains", "remove"]
    operations = [[names[prng.next_int(len(names))], prng.next_int(24)] for _ in range(prng.next_int(24))]
    return {"buckets": 1 + prng.next_int(6), "operations": operations}


@generator("hashing/union-find")
def union_find_operations(prng: Prng) -> dict:
    """Unions and finds over a few elements, with each optimisation switched on or off."""
    size = 1 + prng.next_int(10)
    by_size = prng.next_int(2) == 1
    compress = prng.next_int(2) == 1
    operations = []
    for _ in range(prng.next_int(16)):
        if prng.next_int(3) > 0:
            a = prng.next_int(size)
            b = prng.next_int(size)
            operations.append(["union", a, b])
        else:
            operations.append(["find", prng.next_int(size)])
    return {"size": size, "union_by_size": by_size, "path_compression": compress, "operations": operations}
