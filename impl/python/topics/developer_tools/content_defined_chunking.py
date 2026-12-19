"""Content-defined chunking: cut a stream of bytes into chunks where the content says so, not every
so many bytes. A rolling hash of the last few bytes is kept as the scan moves along, and a chunk ends
wherever the low bits of that hash are all zero, subject to a smallest and a largest chunk size. Chunks
are stored under their hash, so a chunk seen before costs nothing. Insert one byte into the data and
fixed-size chunks all shift and change; content-defined cuts stay where the bytes that caused them are,
and only the chunk around the edit is new."""

from algoviz import TracedText, Tracer

BASE = 31  # the rolling hash treats the window as a number written in this base
MODULUS = 65521  # and keeps it below this prime


def fnv1a(text: str) -> int:
    """32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits."""
    h = 2166136261
    for ch in text:
        h ^= ord(ch)
        h = (h * 16777619) % 4294967296
    return h


def hex4(h: int) -> str:
    """A 32-bit hash folded to 16 bits by xoring its halves, as four hexadecimal digits."""
    folded = (h >> 16) ^ (h % 65536)
    digits = "0123456789abcdef"
    out = ""
    for shift in range(12, -4, -4):
        out += digits[(folded >> shift) % 16]
    return out


def cut(strip: TracedText, chunks: list[str], data: str, start: int, end: int) -> None:
    """End a chunk: data[start:end]. On the strip a bar goes in after it; the strip already holds
    one bar for every earlier chunk."""
    strip.insert(end + len(chunks), "|")
    chunks.append(data[start:end])


def fixed_size(data: str, size: int, strip: TracedText) -> list[str]:
    """Cut every `size` bytes."""
    chunks: list[str] = []
    start = 0
    while start < len(data):
        end = min(start + size, len(data))
        cut(strip, chunks, data, start, end)
        start = end
    return chunks


def content_defined(data: str, window: int, mask: int, smallest: int, largest: int, strip: TracedText,
                    t: Tracer) -> list[str]:
    """Cut after each byte at which the hash of the last `window` bytes has no bit of `mask` set,
    but never before a chunk has `smallest` bytes, and always when it has `largest`."""
    chunks: list[str] = []
    top = 1  # BASE to the power window - 1: the weight of the byte that leaves the window
    for _ in range(window - 1):
        top = (top * BASE) % MODULUS
    h = 0
    start = 0
    for i in range(len(data)):
        if i >= window:  # the oldest byte leaves the window
            h = (h + MODULUS - (ord(data[i - window]) * top) % MODULUS) % MODULUS
        h = (h * BASE + ord(data[i])) % MODULUS  # the new byte enters
        strip.range("window", max(i - window + 1, start) + len(chunks), i + len(chunks))
        t.set("window hash", h)
        length = i + 1 - start
        if length >= largest or (length >= smallest and (h & mask) == 0) or i + 1 == len(data):
            cut(strip, chunks, data, start, i + 1)
            start = i + 1
    strip.range("window", 0, -1)
    return chunks


def store_again(chunks: list[str], stored: list[int], strip: TracedText, t: Tracer) -> int:
    """Look each chunk up in the store by its hash. Return how many bytes are in chunks the store
    does not have, which is what a backup or a transfer of the new version costs."""
    new_bytes = 0
    at = 0  # where the chunk starts on the strip
    for chunk in chunks:
        h = fnv1a(chunk)
        t.set("chunk", chunk)
        t.set("chunk hash", hex4(h))
        known = h in stored
        if not known:
            new_bytes += len(chunk)
        for k in range(len(chunk)):
            strip.mark(at + k, "done" if known else "target")
        at += len(chunk) + 1
    return new_bytes


def new_chunks(chunks: list[str], stored: list[int]) -> int:
    return sum(1 for chunk in chunks if fnv1a(chunk) not in stored)


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Chunk already stored")
    t.legend("target", "New chunk: has to be stored")
    before = input["before"]
    after = input["after"]
    size = input["fixed_size"]
    window = input["window"]
    mask = input["mask"]
    smallest = input["min_size"]
    largest = input["max_size"]
    edited = after != ""
    fixed_before = t.text("fixed, before", before)
    fixed_after = t.text("fixed, after", after) if edited else None
    content_before = t.text("content, before", before)
    content_after = t.text("content, after", after) if edited else None

    chunks = fixed_size(before, size, fixed_before)
    t.set("fixed-size chunks", len(chunks))
    fixed_cost = 0
    fixed_new = 0
    fixed_count = 0
    if fixed_after is not None:
        stored = [fnv1a(chunk) for chunk in chunks]
        again = fixed_size(after, size, fixed_after)
        fixed_cost = store_again(again, stored, fixed_after, t)
        fixed_new = new_chunks(again, stored)
        fixed_count = len(again)
        t.note(f"Cut every {size} bytes, the store lacks {fixed_new} of the {fixed_count} chunks of the new version: "
               f"{fixed_cost} of its {len(after)} bytes have to be stored again")

    chunks = content_defined(before, window, mask, smallest, largest, content_before, t)
    t.set("content-defined chunks", len(chunks))
    if content_after is None:
        forced = sum(1 for chunk in chunks if len(chunk) == largest)
        shortest = min((len(chunk) for chunk in chunks), default=0)
        longest = max((len(chunk) for chunk in chunks), default=0)
        t.note(f"The same {len(before)} bytes cut where the data says so: {len(chunks)} chunks, between "
               f"{shortest} and {longest} bytes long. Chunks cut only because they reached the largest "
               f"size allowed, {largest}: {forced}")
        return
    stored = [fnv1a(chunk) for chunk in chunks]
    again = content_defined(after, window, mask, smallest, largest, content_after, t)
    cost = store_again(again, stored, content_after, t)
    fresh = new_chunks(again, stored)
    t.note(f"Cut by content, the store lacks {fresh} of the {len(again)} chunks: {cost} of {len(after)} bytes have "
           f"to be stored again, against {fixed_cost} with fixed-size chunks")
