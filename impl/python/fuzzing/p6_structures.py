from algoviz import Prng

from . import generator


@generator("linear/xor-linked-list")
def xor_list_operations(prng: Prng) -> dict:
    """Pushes and pops at both ends in a small memory, so it fills and empties, with walks from any pair of addresses."""
    capacity = 1 + prng.next_int(8)
    addresses = list(range(1, capacity + 1))
    prng.shuffle(addresses)
    operations: list[list] = []
    for _ in range(prng.next_int(20)):
        kind = prng.next_int(9)
        if kind < 2:
            operations.append(["push_back", prng.next_int(50)])
        elif kind < 4:
            operations.append(["push_front", prng.next_int(50)])
        elif kind == 4:
            operations.append([["pop_front", "pop_back"][prng.next_int(2)]])
        elif kind == 5:
            operations.append([["forward", "backward"][prng.next_int(2)]])
        elif kind == 6:
            operations.append(["start", 1 + prng.next_int(capacity)])
        else:
            operations.append(["walk", prng.next_int(capacity + 1), prng.next_int(capacity + 1)])
    return {"capacity": capacity, "addresses": addresses, "operations": operations}


@generator("linear/sparse-set")
def sparse_set_operations(prng: Prng) -> dict:
    """Operations on a small universe, so garbage often passes the first check, with clears and listings."""
    universe = 1 + prng.next_int(12)
    names = ["insert", "insert", "insert", "remove", "contains", "contains", "clear", "members"]
    operations: list[list] = []
    for _ in range(prng.next_int(20)):
        name = names[prng.next_int(len(names))]
        if name in ("clear", "members"):
            operations.append([name])
        else:
            operations.append([name, prng.next_int(universe)])
    return {"universe": universe, "seed": prng.next_int(1_000_000), "operations": operations}


@generator("linear/persistent-list")
def persistent_list_operations(prng: Prng) -> dict:
    """Updates of earlier and later versions at positions that are sometimes past the end, and reads of any version."""
    values = [prng.next_int(100) for _ in range(prng.next_int(6))]
    operations: list[list] = []
    for k in range(prng.next_int(10)):
        version = prng.next_int(k + 1)
        kind = prng.next_int(6)
        if kind == 0:
            operations.append(["set", version, prng.next_int(6), prng.next_int(100)])
        elif kind == 1:
            operations.append(["insert", version, prng.next_int(6), prng.next_int(100)])
        elif kind == 2:
            operations.append(["remove", version, prng.next_int(6)])
        elif kind == 3:
            operations.append(["push_front", version, prng.next_int(100)])
        elif kind == 4:
            operations.append(["pop_front", version])
        else:
            operations.append(["get", version, prng.next_int(6)])
    return {"values": values, "operations": operations}


@generator("hashing/double-hashing")
def double_hashing_operations(prng: Prng) -> dict:
    """Small prime tables and many keys, so long sequences, tombstones and a full table all occur."""
    buckets = [5, 7, 11, 13][prng.next_int(4)]
    names = ["add", "add", "add", "contains", "remove"]
    operations = [[names[prng.next_int(len(names))], prng.next_int(80)] for _ in range(prng.next_int(24))]
    return {"buckets": buckets, "operations": operations}


def short_word(prng: Prng) -> str:
    """One to four letters from a small alphabet, so fingerprints often share a quotient or collide."""
    return "".join("abcdefgh"[prng.next_int(8)] for _ in range(1 + prng.next_int(4)))


@generator("hashing/quotient-filter")
def quotient_filter_operations(prng: Prng) -> dict:
    """Few slots and short remainders, so runs, clusters, wrapping, a full filter and false positives occur."""
    operations = [[["add", "add", "query"][prng.next_int(3)], short_word(prng)] for _ in range(prng.next_int(16))]
    return {"quotient_bits": 1 + prng.next_int(3), "remainder_bits": 1 + prng.next_int(4), "operations": operations}


@generator("hashing/simhash")
def simhash_documents(prng: Prng) -> dict:
    """One to three short documents from a small vocabulary, so words repeat and fingerprints are near or far."""
    vocabulary = ["the", "cat", "sat", "on", "a", "mat", "dog", "ran", "red", "bus"]
    documents = []
    for _ in range(1 + prng.next_int(3)):
        words = [vocabulary[prng.next_int(len(vocabulary))] for _ in range(prng.next_int(6))]
        documents.append(" ".join(words))
    return {"bits": 2 + prng.next_int(15), "documents": documents}
