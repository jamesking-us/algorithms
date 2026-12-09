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


@generator("hashing/hash-table-open-addressing")
def probing_operations(prng: Prng) -> dict:
    """Additions and removals over a small range of keys, so runs, tombstones, reuse and growth all occur."""
    names = ["add", "add", "add", "contains", "remove", "remove"]
    operations = [[names[prng.next_int(len(names))], prng.next_int(24)] for _ in range(prng.next_int(28))]
    return {"buckets": 1 + prng.next_int(6), "operations": operations}


def random_word(prng: Prng) -> str:
    """Usually a very short word, so repeats are common; sometimes one long enough to overflow 31 bits."""
    length = 6 + prng.next_int(8) if prng.next_int(5) == 0 else 1 + prng.next_int(2)
    return "".join("abz"[prng.next_int(3)] for _ in range(length))


@generator("hashing/hash-map")
def text_and_lookups(prng: Prng) -> dict:
    """A text of repeated short words in few buckets, then lookups that sometimes hit."""
    words = [random_word(prng) for _ in range(prng.next_int(16))]
    lookups = [random_word(prng) for _ in range(prng.next_int(5))]
    return {"buckets": 1 + prng.next_int(8), "text": " ".join(words), "lookups": lookups}


@generator("hashing/hash-set")
def set_task(prng: Prng) -> dict:
    """Either task, on short sequences drawn from a small range, so duplicates and common values occur."""
    a = [prng.next_int(16) for _ in range(prng.next_int(13))]
    if prng.next_int(2) == 0:
        return {"task": "unique", "buckets": 1 + prng.next_int(8), "a": a}
    b = [prng.next_int(16) for _ in range(prng.next_int(13))]
    return {"task": "intersection", "buckets": 1 + prng.next_int(8), "a": a, "b": b}


@generator("hashing/bloom-filter")
def filter_operations(prng: Prng) -> dict:
    """Additions and queries of words from a small pool, on few bits, so every kind of answer occurs."""
    names = ["add", "query", "query"]
    operations = [[names[prng.next_int(len(names))], random_word(prng)] for _ in range(prng.next_int(20))]
    return {"bits": 1 + prng.next_int(16), "operations": operations}


@generator("hashing/robin-hood-hashing")
def robin_hood_operations(prng: Prng) -> dict:
    """Operations on few buckets and a small range of keys, so swaps, shifts, wrapping and a full table occur."""
    names = ["add", "add", "add", "contains", "remove", "remove"]
    operations = [[names[prng.next_int(len(names))], prng.next_int(30)] for _ in range(prng.next_int(30))]
    return {"buckets": 1 + prng.next_int(10), "operations": operations}


@generator("hashing/ordered-set")
def ordered_set_operations(prng: Prng) -> dict:
    """Additions and every kind of query over a small range of keys, starting from an empty set."""
    operations = []
    for _ in range(prng.next_int(30)):
        kind = prng.next_int(10)
        if kind < 4:
            operations.append(["add", prng.next_int(40)])
        elif kind == 4:
            operations.append(["contains", prng.next_int(40)])
        elif kind == 5:
            operations.append(["first"] if prng.next_int(2) == 0 else ["last"])
        elif kind == 6:
            operations.append(["floor", prng.next_int(44)])
        elif kind == 7:
            operations.append(["ceiling", prng.next_int(44)])
        else:
            low = prng.next_int(40)
            operations.append(["range", low, low + prng.next_int(20)])
    return {"operations": operations}
