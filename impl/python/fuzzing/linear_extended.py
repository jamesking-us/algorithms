from algoviz import Prng

from . import generator

LETTERS = "abcdefghijklmnopqrstuvwxyz_"


def random_word(prng: Prng, most: int) -> str:
    """One to `most` letters, with underscores for spaces."""
    return "".join(LETTERS[prng.next_int(len(LETTERS))] for _ in range(1 + prng.next_int(most)))


@generator("linear/monotonic-stack")
def monotonic_stack_values(prng: Prng) -> dict:
    """Either problem, on up to 14 small values so that ties and long runs both occur."""
    problem = "histogram" if prng.next_int(2) == 0 else "next-greater"
    values = [prng.next_int(10) for _ in range(1 + prng.next_int(14))]
    return {"problem": problem, "values": values}


@generator("linear/monotonic-queue")
def monotonic_queue_values(prng: Prng) -> dict:
    """One to 14 small values, with ties, and a window from 1 to the whole array."""
    values = [prng.next_int(10) for _ in range(1 + prng.next_int(14))]
    return {"k": 1 + prng.next_int(len(values)), "values": values}


@generator("linear/gap-buffer")
def gap_buffer_edits(prng: Prng) -> dict:
    """A small buffer, so that the gap runs out, and moves to anywhere, including past the end."""
    text = random_word(prng, 6) if prng.next_int(3) > 0 else ""
    capacity = len(text) + prng.next_int(4)
    if capacity == 0:
        capacity = 1
    operations = []
    for _ in range(prng.next_int(8)):
        kind = prng.next_int(3)
        if kind == 0:
            operations.append(["insert", random_word(prng, 4)])
        elif kind == 1:
            operations.append(["backspace", prng.next_int(4)])
        else:
            operations.append(["move", prng.next_int(14)])
    return {"capacity": capacity, "text": text, "operations": operations}


@generator("linear/piece-table")
def piece_table_edits(prng: Prng) -> dict:
    """Inserts and deletes at positions inside the document, so that pieces split, empty and vanish."""
    text = random_word(prng, 10) if prng.next_int(4) > 0 else ""
    length = len(text)
    operations = []
    for _ in range(prng.next_int(7)):
        if length > 0 and prng.next_int(3) == 0:
            position = prng.next_int(length)
            count = 1 + prng.next_int(length - position)
            operations.append(["delete", position, count])
            length -= count
        else:
            word = random_word(prng, 4)
            operations.append(["insert", prng.next_int(length + 1), word])
            length += len(word)
    return {"text": text, "operations": operations}


@generator("linear/bitset")
def bitset_operations(prng: Prng) -> dict:
    """Sets of up to 24 elements, and every kind of operation on them."""
    universe = 1 + prng.next_int(24)
    a = sorted({prng.next_int(universe) for _ in range(prng.next_int(8))})
    b = sorted({prng.next_int(universe) for _ in range(prng.next_int(8))})
    operations = []
    for _ in range(prng.next_int(8)):
        kind = prng.next_int(7)
        name = ["A", "B", "C"][prng.next_int(3)]
        if kind == 0:
            operations.append(["add", name, prng.next_int(universe)])
        elif kind == 1:
            operations.append(["remove", name, prng.next_int(universe)])
        elif kind == 2:
            operations.append(["contains", name, prng.next_int(universe)])
        elif kind == 3:
            operations.append(["count", name])
        else:
            operations.append([["union", "intersection", "difference"][kind - 4]])
    return {"universe": universe, "a": a, "b": b, "operations": operations}


@generator("linear/unrolled-linked-list")
def unrolled_list_operations(prng: Prng) -> dict:
    """Small nodes and many operations, so that nodes split, borrow, merge and empty."""
    names = ["append", "append", "insert", "insert", "remove", "remove", "get"]
    operations = []
    for _ in range(prng.next_int(20)):
        name = names[prng.next_int(len(names))]
        if name == "append":
            operations.append([name, prng.next_int(50)])
        elif name == "insert":
            operations.append([name, prng.next_int(12), prng.next_int(50)])
        else:
            operations.append([name, prng.next_int(12)])
    return {"capacity": 2 + prng.next_int(4), "operations": operations}


@generator("linear/sparse-matrix")
def sparse_matrix_triples(prng: Prng) -> dict:
    """A matrix of up to 6 by 6 with distinct positions in a random order, and some empty rows."""
    rows = 1 + prng.next_int(6)
    cols = 1 + prng.next_int(6)
    cells = list(range(rows * cols))
    prng.shuffle(cells)
    triples = []
    for cell in cells[: prng.next_int(rows * cols + 1)]:
        value = prng.next_int(19) - 9
        triples.append([cell // cols, cell % cols, value if value != 0 else 1])
    vector = [prng.next_int(19) - 9 for _ in range(cols)]
    operations = []
    for _ in range(prng.next_int(4)):
        operations.append(["row", prng.next_int(rows)] if prng.next_int(2) == 0 else ["multiply"])
    return {"rows": rows, "cols": cols, "triples": triples, "vector": vector, "operations": operations}
