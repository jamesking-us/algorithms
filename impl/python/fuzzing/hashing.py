from algoviz import Prng

from . import generator


@generator("hashing/hash-table-chaining")
def set_operations(prng: Prng) -> dict:
    """Mostly additions over a small range of keys, so collisions, hits and growth all occur."""
    names = ["add", "add", "add", "contains", "remove"]
    operations = [[names[prng.next_int(len(names))], prng.next_int(24)] for _ in range(prng.next_int(24))]
    return {"buckets": 1 + prng.next_int(6), "operations": operations}
