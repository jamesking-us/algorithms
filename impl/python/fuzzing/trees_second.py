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


@generator("trees/b-plus-tree")
def b_plus_tree_operations(prng: Prng) -> dict:
    """A small order, inserts in random, rising or falling order with repeats, one range scan and a few lookups."""
    order = 3 + prng.next_int(4)
    count = prng.next_int(22)
    direction = prng.next_int(3)
    keys = [prng.next_int(60) for _ in range(count)]
    if direction == 1:
        keys.sort()
    elif direction == 2:
        keys.sort(reverse=True)
    operations: list[list] = [["insert", key] for key in keys]
    if prng.next_int(4) > 0:
        # The scan sits among the inserts, so that later operations meet the marks it left.
        low = prng.next_int(60)
        scan = ["range", low, low + prng.next_int(30)]
        operations.insert(prng.next_int(len(operations) + 1), scan)
    operations += [["contains", prng.next_int(60)] for _ in range(prng.next_int(4))]
    return {"order": order, "operations": operations}


@generator("trees/interval-tree")
def interval_tree_operations(prng: Prng) -> dict:
    """Short intervals over a small range, with repeats and equal starts, and queries of both kinds among them."""
    names = ["insert", "insert", "insert", "insert", "find_overlap", "find_all"]
    operations = []
    for _ in range(prng.next_int(18)):
        name = names[prng.next_int(len(names))]
        low = prng.next_int(30)
        operations.append([name, low, low + prng.next_int(10)])
    return {"operations": operations}


@generator("trees/radix-tree")
def radix_tree_operations(prng: Prng) -> dict:
    """Words over three letters, mostly two, so that links are shared, split and ended inside."""
    names = ["insert", "insert", "insert", "contains", "starts_with"]
    operations = []
    for _ in range(prng.next_int(16)):
        name = names[prng.next_int(len(names))]
        length = 1 + prng.next_int(6)
        word = "".join("aabbc"[prng.next_int(5)] for _ in range(length))
        operations.append([name, word])
    return {"operations": operations}


def merkle_block(prng: Prng) -> str:
    """A short block over a few characters, so that equal blocks turn up in different places."""
    return "".join("abc12"[prng.next_int(5)] for _ in range(1 + prng.next_int(3)))


@generator("trees/merkle-tree")
def merkle_tree_operations(prng: Prng) -> dict:
    """One to nine blocks, proofs checked with the right block and with others, and often a copy that differs in a few."""
    blocks = [merkle_block(prng) for _ in range(1 + prng.next_int(9))]
    operations: list[list] = []
    for _ in range(prng.next_int(4)):
        index = prng.next_int(len(blocks))
        operations.append(["prove", index])
        for _ in range(prng.next_int(3)):
            honest = prng.next_int(2) == 0
            operations.append(["verify", blocks[index] if honest else merkle_block(prng)])
    copy: list[str] = []
    if prng.next_int(3) > 0:
        copy = list(blocks)
        for _ in range(prng.next_int(4)):
            copy[prng.next_int(len(copy))] = merkle_block(prng)
    return {"blocks": blocks, "operations": operations, "copy": copy}
