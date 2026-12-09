from algoviz import Prng

from . import generator


@generator("trees/binary-search-tree")
def tree_operations(prng: Prng) -> dict:
    """Mostly inserts, with searches and removals over a small range of keys."""
    names = ["insert", "insert", "insert", "contains", "remove"]
    operations = [[names[prng.next_int(len(names))], prng.next_int(16)] for _ in range(prng.next_int(20))]
    return {"operations": operations}
