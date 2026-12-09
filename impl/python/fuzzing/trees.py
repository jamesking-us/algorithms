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
