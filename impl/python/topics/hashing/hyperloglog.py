"""HyperLogLog: estimate how many different items a stream holds from a few small registers,
each remembering the longest run of leading zeros seen among the hashes sent to it."""

from algoviz import Tracer, fmath

HASH_BITS = 16  # every item is hashed to this many bits


def hash_of(item: int) -> int:
    """A 16-bit hash of a non-negative integer, scrambled so that every bit looks like a coin toss."""
    h = (item + 0x9E3779B9) & 0xFFFFFFFF  # keep 32 bits: the same in every language
    h ^= h >> 16
    h = (h * 0x85EBCA6B) & 0xFFFFFFFF
    h ^= h >> 13
    h = (h * 0xC2B2AE35) & 0xFFFFFFFF
    h ^= h >> 16
    return h >> 16  # the top 16 of the 32 bits


def bits(value: int, width: int) -> str:
    """A number written in binary with exactly `width` digits."""
    text = ""
    for k in range(width - 1, -1, -1):
        text += "1" if (value >> k) & 1 == 1 else "0"
    return text


def alpha(m: int) -> float:
    """The constant that corrects the bias of the harmonic mean for m registers."""
    if m == 16:
        return 0.673
    if m == 32:
        return 0.697
    if m == 64:
        return 0.709
    return 0.7213 / (1.0 + 1.079 / m)


class HyperLogLog:
    """A counter of distinct items with 2^index_bits registers, for index_bits from 4 to 8."""

    def __init__(self, t: Tracer, index_bits: int) -> None:
        self.t = t
        self.index_bits = index_bits
        self.rest_bits = HASH_BITS - index_bits
        self.registers = t.array("registers", [0] * (1 << index_bits))

    def register_of(self, item: int) -> int:
        """Which register an item is sent to: the first index_bits bits of its hash."""
        return hash_of(item) >> self.rest_bits

    def rank_of(self, item: int) -> int:
        """Where the first 1 is among the remaining bits of the hash, counting from 1.

        A hash whose remaining bits are all 0 gets one more than their number.
        """
        rest = hash_of(item) & ((1 << self.rest_bits) - 1)
        rank = 1
        probe = 1 << (self.rest_bits - 1)
        while probe > 0 and rest & probe == 0:
            rank += 1
            probe >>= 1
        return rank

    def raises(self, item: int) -> bool:
        """Whether adding the item would change a register. Untraced."""
        return self.rank_of(item) > self.registers.peek(self.register_of(item))

    def add(self, item: int) -> None:
        """Take one item of the stream into account."""
        h = hash_of(item)
        register = self.register_of(item)
        rank = self.rank_of(item)
        rest = h & ((1 << self.rest_bits) - 1)
        self.t.set("hash", f"{item}: {bits(register, self.index_bits)} | {bits(rest, self.rest_bits)}")
        self.registers.pointer("register", register)
        self.t.set("rank", rank)
        if rank > self.registers.get(register):
            self.registers.set(register, rank)  # a register keeps the largest rank it has seen

    def estimate(self) -> int:
        """About how many different items have been added."""
        m = self.registers.size()
        total = 0.0  # the sum of 2^-register over all registers
        zeros = 0
        for j in range(m):
            value = self.registers.peek(j)
            total += 1.0 / (1 << value)
            if value == 0:
                zeros += 1
        raw = int(alpha(m) * m * m / total)
        self.t.set("zero registers", zeros)
        self.t.set("raw estimate", raw)
        estimate = raw
        if raw <= 5 * m // 2 and zeros > 0:
            # Few items and registers still untouched: counting the untouched ones is more accurate.
            estimate = int(m * fmath.log(m / zeros))
            self.t.note(
                f"The raw estimate {raw} is small and {zeros} of the {m} registers are still zero: "
                f"use {m} × ln({m}/{zeros}) instead"
            )
        self.t.set("estimate", estimate)
        return estimate

    def to_list(self) -> list[int]:
        """The registers, untraced."""
        return self.registers.to_list()


def run(input: dict, t: Tracer) -> None:
    counter = HyperLogLog(t, input["index_bits"])
    shown = input["shown"]  # this many items are shown in full; after that, only those that raise a register
    seen: set[int] = set()  # the exact answer, which costs the memory the registers save
    added = 0
    for stream in input["streams"]:
        for item in stream:
            if added == shown:
                t.note("From here on, only the items that raise a register are shown")
            quiet = added >= shown and not counter.raises(item)
            if quiet:
                t.pause()
            counter.add(item)
            if quiet:
                t.resume()
            seen.add(item)
            added += 1
        estimate = counter.estimate()
        t.note(f"After {added} items the estimate is {estimate} distinct items. The true count is {len(seen)}")
