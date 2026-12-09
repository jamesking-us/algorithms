from algoviz import Prng

from . import generator


def key_operations(prng: Prng, names: list[str], largest: int, count: int) -> list[list]:
    """Up to `count` operations on keys below `largest`, so that keys repeat and crowd together."""
    return [[names[prng.next_int(len(names))], prng.next_int(largest)] for _ in range(prng.next_int(count + 1))]


@generator("hashing/extendible-hashing")
def extendible_operations(prng: Prng) -> dict:
    """Small pages and a small pool of them, so that splits, doublings and refusals all occur."""
    operations = key_operations(prng, ["add", "add", "add", "contains"], 70, 24)
    return {"capacity": 1 + prng.next_int(3), "pages": 2 + prng.next_int(7), "operations": operations}


@generator("hashing/linear-hashing")
def linear_operations(prng: Prng) -> dict:
    """Few buckets of few keys, room for a handful more, so that overflows, splits and new rounds occur."""
    initial = 1 + prng.next_int(3)
    operations = key_operations(prng, ["add", "add", "add", "contains"], 80, 24)
    return {"buckets": initial, "capacity": 1 + prng.next_int(3), "room": initial + prng.next_int(9), "operations": operations}


@generator("hashing/hopscotch-hashing")
def hopscotch_operations(prng: Prng) -> dict:
    """A small table and a short reach, so that keys hop back and some inserts are refused."""
    buckets = 2 + prng.next_int(10)
    operations = key_operations(prng, ["add", "add", "add", "contains", "remove"], 50, 24)
    return {"buckets": buckets, "reach": 1 + prng.next_int(min(buckets, 5)), "operations": operations}


def short_word(prng: Prng) -> str:
    """One to three letters from a small alphabet, so that the same word comes up again."""
    return "".join("abxyz"[prng.next_int(5)] for _ in range(1 + prng.next_int(3)))


@generator("hashing/cuckoo-filter")
def filter_operations(prng: Prng) -> dict:
    """Words added to, asked about and removed from a filter of 2 to 8 buckets, small enough to fill."""
    names = ["add", "add", "add", "query", "remove"]
    operations = [[names[prng.next_int(len(names))], short_word(prng)] for _ in range(prng.next_int(25))]
    return {
        "buckets": [2, 4, 8][prng.next_int(3)],
        "slots": 1 + prng.next_int(3),
        "seed": prng.next_int(1000),
        "operations": operations,
    }


@generator("hashing/minhash")
def minhash_documents(prng: Prng) -> dict:
    """Two or three short documents over a few letters, so that shingles are shared and repeated."""
    width = 1 + prng.next_int(3)
    documents = []
    for _ in range(2 + prng.next_int(2)):
        length = width + prng.next_int(9)
        documents.append("".join("ab c"[prng.next_int(4)] for _ in range(length)))
    return {"shingle": width, "hashes": 1 + prng.next_int(6), "documents": documents}


@generator("hashing/perfect-hashing")
def perfect_keys(prng: Prng) -> dict:
    """One to ten distinct keys below 101, sometimes evenly spaced so that the first hash is uneven."""
    count = 1 + prng.next_int(10)
    if prng.next_int(3) == 0:
        step = 1 + prng.next_int(12)
        start = prng.next_int(101 - step * (count - 1)) if step * (count - 1) < 101 else 0
        keys = [start + step * i for i in range(count) if start + step * i < 101]
    else:
        keys = []
        while len(keys) < count:
            key = prng.next_int(101)
            if key not in keys:
                keys.append(key)
    lookups = [prng.next_int(101) for _ in range(prng.next_int(6))]
    return {"keys": keys, "seed": prng.next_int(1000), "lookups": lookups}
