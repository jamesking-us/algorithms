from algoviz import Prng

from . import generator


@generator("trees/splay-tree")
def splay_tree_operations(prng: Prng) -> dict:
    """Inserts in random, rising or falling order, then searches and removals that hit and miss."""
    count = prng.next_int(14)
    order = prng.next_int(3)
    keys = [prng.next_int(30) for _ in range(count)]
    if order == 1:
        keys.sort()
    elif order == 2:
        keys.sort(reverse=True)
    operations = [["insert", key] for key in keys]
    names = ["contains", "contains", "remove", "insert"]
    for _ in range(prng.next_int(10)):
        operations.append([names[prng.next_int(len(names))], prng.next_int(30)])
    return {"operations": operations}


@generator("trees/treap")
def treap_operations(prng: Prng) -> dict:
    """A seed for the priorities, and inserts, searches and removals over a small range of keys."""
    count = prng.next_int(14)
    order = prng.next_int(3)
    keys = [prng.next_int(30) for _ in range(count)]
    if order == 1:
        keys.sort()
    elif order == 2:
        keys.sort(reverse=True)
    operations = [["insert", key] for key in keys]
    names = ["contains", "remove", "remove", "insert"]
    for _ in range(prng.next_int(10)):
        operations.append([names[prng.next_int(len(names))], prng.next_int(30)])
    return {"seed": prng.next_int(1000), "operations": operations}
