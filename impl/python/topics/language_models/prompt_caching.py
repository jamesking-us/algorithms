"""Prompt caching: every request of an agent session re-sends the whole prompt, block after block.
The cache remembers the prefixes of earlier requests by their hash. The longest prefix found there
is billed at the cheap read rate, the rest at the write rate, and the new prefix is stored for the
next request. An entry that is not read again within the time to live expires.

No language model runs here: the requests are scripted, and a block's text is a short label that
stands for its content. The prices are illustrative."""

from algoviz import Tracer

FNV_OFFSET = 2166136261
FNV_PRIME = 16777619

KEY, TOKENS, EXPIRES, READS = 0, 1, 2, 3  # the columns of the cache table
READ, WRITTEN, COST, UNCACHED = 0, 1, 2, 3  # the rows of the bill


def fnv1a(h: int, text: str) -> int:
    """Carry the 32-bit FNV-1a hash `h` on over the characters of `text`."""
    for ch in text:
        h ^= ord(ch)
        h = (h * FNV_PRIME) & 0xFFFFFFFF
    return h


def prefix_keys(blocks: list) -> list[int]:
    """keys[k] is the hash of blocks 0..k together: change one block and every later key changes."""
    keys = []
    h = FNV_OFFSET
    for name, text, _ in blocks:
        h = fnv1a(h, name + ":" + text + "\n")
        keys.append(h)
    return keys


def short(key: int) -> str:
    """The last four hexadecimal digits of a key, to show in a cell."""
    return "".join("0123456789abcdef"[(key >> shift) & 15] for shift in (12, 8, 4, 0))


class PromptCache:
    """Stored prefixes by key. Each lives `ttl` minutes after it was last written or read."""

    def __init__(self, ttl: int, t: Tracer) -> None:
        self.ttl = ttl
        self.entries = t.table("cache", [], ["key", "tokens", "expires", "reads"])
        self.row_of: dict[int, int] = {}  # key -> row of the live entry
        self.keys: list[int] = []  # by row
        self.expires: list[int] = []  # by row
        self.reads: list[int] = []  # by row

    def expire(self, now: int) -> None:
        """Drop every entry whose time has run out."""
        for row in range(len(self.keys)):
            if self.row_of.get(self.keys[row]) == row and self.expires[row] <= now:
                del self.row_of[self.keys[row]]
                self.entries.mark(row, EXPIRES, "rejected")

    def read(self, key: int, now: int) -> bool:
        """Is this prefix stored? Reading it keeps it alive for another `ttl`."""
        if key not in self.row_of:
            return False
        row = self.row_of[key]
        self.expires[row] = now + self.ttl
        self.reads[row] += 1
        self.entries.set(row, EXPIRES, self.expires[row])
        self.entries.set(row, READS, self.reads[row])
        return True

    def write(self, key: int, tokens: int, now: int, label: str) -> None:
        """Store a new prefix."""
        row = self.entries.add_row(label)
        self.row_of[key] = row
        self.keys.append(key)
        self.expires.append(now + self.ttl)
        self.reads.append(0)
        self.entries.set_text(row, KEY, short(key))
        self.entries.set(row, TOKENS, tokens)
        self.entries.set(row, EXPIRES, now + self.ttl)
        self.entries.set(row, READS, 0)


def serve(requests: list, prices: dict, ttl: int, t: Tracer) -> tuple[int, int]:
    """Bill every request with the cache. Return the total cost with it and without it."""
    longest = max(requests, key=lambda request: len(request["blocks"]))["blocks"]
    numbers = [str(c + 1) for c in range(len(requests))]
    prompt = t.table("prompt", [f"{k + 1} {block[0]}" for k, block in enumerate(longest)], numbers)
    bill = t.table("bill", ["tokens read", "tokens written", "cost", "cost uncached"], numbers)
    cache = PromptCache(ttl, t)
    chart = t.plot("total cost", ["with cache", "without cache"], "request", "cost")
    total = 0
    total_uncached = 0
    tokens_read = 0
    tokens_sent = 0
    for c, request in enumerate(requests):
        now = request["at"]
        blocks = request["blocks"]
        t.set("minute", now)
        cache.expire(now)
        for k, block in enumerate(blocks):
            prompt.set(k, c, block[2])
        keys = prefix_keys(blocks)

        # The longest stored prefix: try the whole request first, then one block fewer each time.
        hit = len(blocks)
        while hit > 0:
            prompt.get(hit - 1, c)
            if cache.read(keys[hit - 1], now):
                break
            hit -= 1
        read = 0
        written = 0
        for k, block in enumerate(blocks):
            if k < hit:
                read += block[2]
                prompt.mark(k, c, "done")
            else:
                written += block[2]
                prompt.mark(k, c, "frontier")
        if hit < len(blocks):
            cache.write(keys[-1], read + written, now, f"request {c + 1}")
        if hit == 0 and c > 0:
            t.note(f"Request {c + 1}: no stored prefix matches, not even the first block alone. "
                   f"All {written} tokens are written again")

        cost = read * prices["cache_read"] + written * prices["cache_write"]
        uncached = (read + written) * prices["input"]
        bill.set(READ, c, read)
        bill.set(WRITTEN, c, written)
        bill.set(COST, c, cost)
        bill.set(UNCACHED, c, uncached)
        total += cost
        total_uncached += uncached
        tokens_read += read
        tokens_sent += read + written
        chart.add("with cache", c + 1, total)
        chart.add("without cache", c + 1, total_uncached)
        t.set("cache hit rate", f"{100 * tokens_read // tokens_sent}%")
    t.set("total cost", total)
    t.set("total cost uncached", total_uncached)
    return total, total_uncached


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Cache read")
    t.legend("frontier", "Cache write")
    t.legend("rejected", "Expired")
    serve(input["requests"], input["prices"], input["ttl"], t)
