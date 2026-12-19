"""Compressed posting lists: the sorted ids of the documents that contain a word, stored as the
gaps between them, and those gaps written with variable-byte or Elias-gamma codes. Two lists are
intersected by merging, or by galloping through the long one when the other is short. Last, the
first list is split into blocks of 2^b ids and each block stored the cheaper way, as a sorted
array of offsets or as a bitmap, as Roaring bitmaps do.
"""

from algoviz import TracedGrid, TracedText, Tracer

ID, GAP, VBYTE, GAMMA = 0, 1, 2, 3  # the rows of a posting list's table
KIND, BITS = 0, 1  # the first columns of the containers table; offsets or bitmap bits follow
WINDOW = 24  # the stream shows only its last bits, so that a long list stays readable


def vbyte_bits(gap: int) -> int:
    """Variable-byte: seven bits of the number per byte, the eighth says whether another byte follows."""
    size = 8
    while gap >= 128:
        gap //= 128
        size += 8
    return size


def gamma_code(gap: int) -> str:
    """Elias gamma: the number in binary, after as many 0s as it has digits after the first."""
    digits = ""
    while gap > 0:
        digits = str(gap % 2) + digits
        gap //= 2
    return "0" * (len(digits) - 1) + digits


def posting_table(word: str, ids: list[int], t: Tracer) -> TracedGrid:
    """A table with the ids in its first row; the gaps and their code sizes are filled in by `encode`."""
    empty = [None] * len(ids)
    return t.grid(word, {"values": [list(ids), list(empty), list(empty), list(empty)],
                         "row_labels": ["id", "gap", "vbyte bits", "gamma bits"],
                         "col_labels": [str(i) for i in range(len(ids))]})


def encode(word: str, table: TracedGrid, stream: TracedText, t: Tracer) -> None:
    """Write each id as its gap from the one before, and size the gap in both codes."""
    stream.clear()
    previous = 0
    vbyte = 0
    gamma = 0
    for i in range(table.cols()):
        doc = table.get(ID, i)
        gap = doc - previous
        previous = doc
        table.set(GAP, i, gap)
        table.set(VBYTE, i, vbyte_bits(gap))
        code = gamma_code(gap)
        table.set(GAMMA, i, len(code))
        overflow = min(stream.size(), stream.size() + len(code) - WINDOW)
        if overflow > 0:
            stream.remove(0, overflow)  # the oldest bits scroll off the front
        stream.append(code)
        vbyte += vbyte_bits(gap)
        gamma += len(code)
    t.note(f"{word}: {table.cols()} ids take {32 * table.cols()} bits as 32-bit numbers, "
           f"{vbyte} as variable bytes, {gamma} in Elias gamma")


def merge(a: TracedGrid, b: TracedGrid, t: Tracer) -> list[int]:
    """Walk both lists together, always advancing the one with the smaller id."""
    found: list[int] = []
    comparisons = 0
    i = 0
    j = 0
    while i < a.cols() and j < b.cols():
        x = a.get(ID, i)
        y = b.get(ID, j)
        comparisons += 1
        t.set("comparisons", comparisons)
        if x == y:
            a.mark(ID, i, "target")
            b.mark(ID, j, "target")
            found.append(x)
            i += 1
            j += 1
        elif x < y:
            i += 1
        else:
            j += 1
    t.note(f"Merging: {comparisons} comparisons, at most one per id of the two lists")
    return found


def gallop(long: TracedGrid, short: TracedGrid, t: Tracer) -> list[int]:
    """For each id of the short list, look ahead in the long one 1, 2, 4, 8 ... places, then binary search."""
    found: list[int] = []
    probes = 0
    lo = 0  # everything in the long list before lo is smaller than the ids still to find
    n = long.cols()
    for j in range(short.cols()):
        y = short.get(ID, j)
        below = lo - 1  # the last position known to hold an id smaller than y
        step = 1
        high = n  # the first position known to hold an id of at least y, or n
        while lo + step - 1 < n:
            probe = lo + step - 1
            probes += 1
            long.mark(ID, probe, "visited")
            if long.get(ID, probe) >= y:
                high = probe
                break
            below = probe
            step *= 2
        left = below + 1
        right = high
        while left < right:
            middle = (left + right) // 2
            probes += 1
            long.mark(ID, middle, "visited")
            if long.get(ID, middle) >= y:
                right = middle
            else:
                left = middle + 1
        t.set("probes", probes)
        if left < n and long.value(ID, left) == y:
            long.mark(ID, left, "target")
            found.append(y)
            lo = left + 1
        else:
            lo = left
    t.note(f"Galloping: {probes} probes of the long list")
    return found


def containers(word: str, table: TracedGrid, block_bits: int, t: Tracer) -> None:
    """Split the ids into blocks of 2^b and store each block as an array of offsets or as a bitmap."""
    size = 1 << block_bits
    columns = ["kind", "bits"] + [str(offset) for offset in range(size)]
    store = t.table(f"{word} containers", [], columns)
    total = 0
    i = 0
    while i < table.cols():
        block = table.value(ID, i) // size
        members: list[int] = []
        while i < table.cols() and table.value(ID, i) // size == block:
            members.append(table.value(ID, i) % size)
            i += 1
        row = store.add_row(f"{block * size}-{block * size + size - 1}")
        # An array costs b bits per id, a bitmap one bit per possible id: take the smaller.
        if len(members) * block_bits <= size:
            store.set_text(row, KIND, "array")
            store.set(row, BITS, len(members) * block_bits)
            for k in range(len(members)):
                store.set(row, BITS + 1 + k, members[k])
            total += len(members) * block_bits
        else:
            store.set_text(row, KIND, "bitmap")
            store.set(row, BITS, size)
            for offset in members:
                store.set(row, BITS + 1 + offset, 1)
            total += size
    t.note(f"{store.rows()} containers hold the {table.cols()} ids of {word} in {total} bits")


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "In both")
    t.legend("visited", "Probed")
    first, second = input["lists"]
    a = posting_table(first["word"], first["ids"], t)
    b = posting_table(second["word"], second["ids"], t)
    stream = t.text("gamma stream", "")
    encode(first["word"], a, stream, t)
    encode(second["word"], b, stream, t)
    found = merge(a, b, t)
    long, short = (a, b) if a.cols() >= b.cols() else (b, a)
    again = gallop(long, short, t)
    if again != found:
        raise AssertionError("galloping and merging disagree")
    t.set("in both", ", ".join(str(doc) for doc in found) if found else "none")
    containers(first["word"], a, input["block_bits"], t)
