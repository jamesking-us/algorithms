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
