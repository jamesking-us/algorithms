from algoviz import Prng

from . import generator


@generator("trees/binary-search-tree")
def tree_operations(prng: Prng) -> dict:
    """Mostly inserts, with searches and removals over a small range of keys."""
    names = ["insert", "insert", "insert", "contains", "remove"]
    operations = [[names[prng.next_int(len(names))], prng.next_int(16)] for _ in range(prng.next_int(20))]
    return {"operations": operations}


@generator("trees/binary-tree-traversals")
def tree_and_traversal(prng: Prng) -> dict:
    """A random shape in level order, sometimes empty, and one of the four traversals."""
    names = ["preorder", "inorder", "postorder", "levelorder"]
    values: list[int | None] = []
    places = 1 if prng.next_int(8) > 0 else 0  # positions in the list that a parent has opened
    while places > 0 and len(values) < 24:
        places -= 1
        if not values or prng.next_int(3) > 0:
            values.append(prng.next_int(100))
            places += 2
        else:
            values.append(None)
    return {"tree": values, "traversal": names[prng.next_int(len(names))]}


@generator("trees/avl-tree")
def avl_operations(prng: Prng) -> dict:
    """Inserts in random, rising or falling order, with a few searches and repeated keys."""
    count = prng.next_int(16)
    shape = prng.next_int(4)  # 0 rising, 1 falling, otherwise random
    operations = []
    for k in range(count):
        if prng.next_int(5) == 0:
            operations.append(["contains", prng.next_int(24)])
        elif shape >= 2:
            operations.append(["insert", prng.next_int(24)])
        else:
            operations.append(["insert", k if shape == 0 else count - k])
    return {"operations": operations}


@generator("trees/trie")
def trie_operations(prng: Prng) -> dict:
    """Short words over two letters, so prefixes are shared and searches often hit."""
    names = ["insert", "insert", "insert", "contains", "starts_with"]
    operations = []
    for _ in range(prng.next_int(14)):
        name = names[prng.next_int(len(names))]
        length = 1 + prng.next_int(4)
        word = "".join("ab"[prng.next_int(2)] for _ in range(length))
        operations.append([name, word])
    return {"operations": operations}


@generator("trees/binary-heap")
def heap_operations(prng: Prng) -> dict:
    """A small heap, sometimes built from values, with enough operations to fill it and to drain it."""
    capacity = prng.next_int(9)
    values = [prng.next_int(30) for _ in range(prng.next_int(capacity + 1))] if prng.next_int(2) else []
    names = ["insert", "insert", "insert", "extract_min", "extract_min", "peek"]
    operations = []
    for _ in range(prng.next_int(16)):
        name = names[prng.next_int(len(names))]
        operations.append([name, prng.next_int(30)] if name == "insert" else [name])
    return {"capacity": capacity, "values": values, "operations": operations}


@generator("trees/priority-queue")
def queue_operations(prng: Prng) -> dict:
    """Operations on a small queue of either kind, with ties and changes to items that have left; or lists to merge."""
    if prng.next_int(4) == 0:
        lists = []
        for _ in range(prng.next_int(5)):
            values, value = [], 0
            for _ in range(prng.next_int(6)):
                value += prng.next_int(10)  # never falling, so each list is sorted
                values.append(value)
            lists.append(values)
        return {"lists": lists}
    capacity = prng.next_int(7)
    names = ["push", "push", "push", "pop", "pop", "peek", "change_priority"]
    operations = []
    pushes = 0
    for _ in range(prng.next_int(18)):
        name = names[prng.next_int(len(names))]
        if name == "push":
            operations.append([name, prng.next_int(12)])
            pushes += 1
        elif name == "change_priority":
            operations.append([name, prng.next_int(pushes + 1), prng.next_int(12)])
        else:
            operations.append([name])
    return {"capacity": capacity, "first": "highest" if prng.next_int(2) else "lowest", "operations": operations}


@generator("trees/segment-tree")
def segment_tree_operations(prng: Prng) -> dict:
    """One to nine values, so the tree is often padded, with range sums and point updates."""
    n = 1 + prng.next_int(9)
    values = [prng.next_int(20) for _ in range(n)]
    operations = []
    for _ in range(prng.next_int(6)):
        if prng.next_int(3) == 0:
            operations.append(["update", prng.next_int(n), prng.next_int(20)])
        else:
            lo = prng.next_int(n)
            operations.append(["range_sum", lo, lo + prng.next_int(n - lo)])
    return {"values": values, "operations": operations}


@generator("trees/fenwick-tree")
def fenwick_tree_operations(prng: Prng) -> dict:
    """Up to twelve values, sometimes none, with prefix sums, range sums and point updates."""
    n = prng.next_int(13)
    values = [prng.next_int(20) for _ in range(n)]
    operations = []
    for _ in range(prng.next_int(6) if n > 0 else 0):
        kind = prng.next_int(3)
        if kind == 0:
            operations.append(["prefix_sum", 1 + prng.next_int(n)])
        elif kind == 1:
            lo = 1 + prng.next_int(n)
            operations.append(["range_sum", lo, lo + prng.next_int(n - lo + 1)])
        else:
            operations.append(["add", 1 + prng.next_int(n), prng.next_int(10)])
    return {"values": values, "operations": operations}


@generator("trees/red-black-tree")
def red_black_tree_operations(prng: Prng) -> dict:
    """Inserts of small keys in random, rising or falling order, with repeats, then a few searches."""
    count = prng.next_int(16)
    order = prng.next_int(3)
    keys = [prng.next_int(40) for _ in range(count)]
    if order == 1:
        keys.sort()
    elif order == 2:
        keys.sort(reverse=True)
    operations = [["insert", key] for key in keys]
    operations += [["contains", prng.next_int(40)] for _ in range(prng.next_int(4))]
    return {"operations": operations}


@generator("trees/b-tree")
def b_tree_operations(prng: Prng) -> dict:
    """A small order and inserts in random, rising or falling order, with repeats, then a few searches."""
    order = 3 + prng.next_int(4)
    count = prng.next_int(20)
    direction = prng.next_int(3)
    keys = [prng.next_int(60) for _ in range(count)]
    if direction == 1:
        keys.sort()
    elif direction == 2:
        keys.sort(reverse=True)
    operations = [["insert", key] for key in keys]
    operations += [["contains", prng.next_int(60)] for _ in range(prng.next_int(4))]
    return {"order": order, "operations": operations}
