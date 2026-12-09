from algoviz import Prng

from . import generator


@generator("hashing/cuckoo-hashing")
def cuckoo_operations(prng: Prng) -> dict:
    """Operations on few buckets and a small range of keys, so shared homes, eviction chains and rebuilds occur."""
    names = ["add", "add", "add", "contains", "remove"]
    operations = [[names[prng.next_int(len(names))], prng.next_int(60)] for _ in range(prng.next_int(24))]
    return {"buckets": 1 + prng.next_int(6), "operations": operations}


def short_word(prng: Prng) -> str:
    """One to three letters from a small alphabet, so the same word comes up again."""
    return "".join("abxyz"[prng.next_int(5)] for _ in range(1 + prng.next_int(3)))


@generator("hashing/consistent-hashing")
def ring_operations(prng: Prng) -> dict:
    """Servers joining and leaving a ring of one to three points each, with keys stored and looked up in between."""
    servers = ["A", "B", "C", "D", "E"][: 1 + prng.next_int(5)]
    operations = [["join", servers[prng.next_int(len(servers))]]]
    for _ in range(prng.next_int(24)):
        kind = prng.next_int(8)
        if kind == 0:
            operations.append(["join", servers[prng.next_int(len(servers))]])
        elif kind == 1:
            operations.append(["leave", servers[prng.next_int(len(servers))]])
        elif kind == 2:
            operations.append(["lookup", short_word(prng)])
        else:
            operations.append(["put", short_word(prng)])
    return {"replicas": 1 + prng.next_int(3), "servers": servers, "operations": operations}


@generator("hashing/count-min-sketch")
def sketch_operations(prng: Prng) -> dict:
    """Words added to and looked up in a table of one to four rows, narrow enough for collisions in every row."""
    operations = []
    for _ in range(prng.next_int(24)):
        name = "estimate" if prng.next_int(4) == 0 else "add"
        operations.append([name, short_word(prng)])
    return {"rows": 1 + prng.next_int(4), "columns": 1 + prng.next_int(10), "operations": operations}


@generator("hashing/hyperloglog")
def distinct_streams(prng: Prng) -> dict:
    """One to three streams of numbers below 200 with repeats, counted in 16, 32 or 64 registers."""
    streams = []
    for _ in range(1 + prng.next_int(3)):
        streams.append([prng.next_int(200) for _ in range(prng.next_int(25))])
    return {"index_bits": 4 + prng.next_int(3), "shown": prng.next_int(12), "streams": streams}


@generator("linear/lfu-cache")
def lfu_operations(prng: Prng) -> dict:
    """Gets and puts on a few keys in a small cache, so counts climb, tie, and keys are evicted."""
    operations = []
    for _ in range(prng.next_int(24)):
        if prng.next_int(2) == 0:
            operations.append(["get", prng.next_int(8)])
        else:
            operations.append(["put", prng.next_int(8), prng.next_int(100)])
    return {"capacity": 1 + prng.next_int(4), "buckets": 1 + prng.next_int(6), "operations": operations}


def rope_piece(prng: Prng) -> str:
    """One to four letters."""
    return "".join("abcdefgh_"[prng.next_int(9)] for _ in range(1 + prng.next_int(4)))


@generator("linear/rope")
def rope_operations(prng: Prng) -> dict:
    """A rope of up to five pieces, then lookups, concatenations, splits, insertions and deletions at valid positions."""
    pieces = [rope_piece(prng) for _ in range(prng.next_int(6))]
    length = sum(len(piece) for piece in pieces)
    operations: list[list] = []
    for _ in range(prng.next_int(10)):
        kind = prng.next_int(5)
        if kind == 0 and length > 0:
            operations.append(["index", prng.next_int(length)])
        elif kind == 1:
            more = [rope_piece(prng) for _ in range(1 + prng.next_int(3))]
            operations.append(["concat", more])
            length += sum(len(piece) for piece in more)
        elif kind == 2:
            at = prng.next_int(length + 1)
            operations.append(["split", at])
            length = at
        elif kind == 3:
            piece = rope_piece(prng)
            operations.append(["insert", prng.next_int(length + 1), piece])
            length += len(piece)
        else:
            start = prng.next_int(length + 1)
            end = start + prng.next_int(length - start + 1)
            operations.append(["delete", start, end])
            length -= end - start
    return {"pieces": pieces, "operations": operations}
