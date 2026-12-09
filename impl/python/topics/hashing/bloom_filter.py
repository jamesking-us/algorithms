"""A Bloom filter: a few bits per key answer "was this key added?" with "definitely not"
or "probably yes", without storing the keys."""

from algoviz import Tracer

MULTIPLIERS = [31, 37, 41]  # one hash function for each multiplier


def hash_of(word: str, multiplier: int) -> int:
    """A number computed from every letter of the word. Each multiplier gives a different function."""
    h = 0
    for letter in word:
        h = (h * multiplier + ord(letter)) & 0x7FFFFFFF  # keep 31 bits: the same in every language
    return h


class BloomFilter:
    """A set of words that can be added to and asked about, but never listed or removed from."""

    def __init__(self, t: Tracer, size: int) -> None:
        self.t = t
        self.bits = t.array("bits", [0] * size)

    def positions(self, word: str) -> list[int]:
        """The three bits that belong to a word: one from each hash function."""
        return [hash_of(word, multiplier) % self.bits.size() for multiplier in MULTIPLIERS]

    def _locate(self, word: str) -> list[int]:
        """Hash the word three ways and point at its three bits."""
        positions = self.positions(word)
        self.t.set("hash", f"{word}: bits {positions[0]}, {positions[1]}, {positions[2]}")
        for k in range(len(positions)):
            self.bits.pointer(f"h{k + 1}", positions[k])
        return positions

    def add(self, word: str) -> None:
        """Set the word's three bits."""
        for position in self._locate(word):
            self.bits.set(position, 1)

    def might_contain(self, word: str) -> bool:
        """False means the word was never added. True means it probably was."""
        for position in self._locate(word):
            if self.bits.get(position) == 0:
                self.t.note(f"{word}: definitely not added, because bit {position} is 0")
                return False
        self.t.note(f"{word}: probably added, because all three bits are 1")
        return True

    def to_list(self) -> list[int]:
        """The bits, untraced."""
        return self.bits.to_list()


def run(input: dict, t: Tracer) -> None:
    words = BloomFilter(t, input["bits"])
    for name, word in input["operations"]:
        if name == "add":
            words.add(word)
        elif name == "query":
            words.might_contain(word)
