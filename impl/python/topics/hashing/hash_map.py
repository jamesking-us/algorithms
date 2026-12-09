"""A hash map with separate chaining, used to count how often each word of a text occurs."""

from algoviz import Tracer


def hash_of(word: str) -> int:
    """A number computed from every letter of the word, in order."""
    h = 0
    for letter in word:
        h = (h * 31 + ord(letter)) & 0x7FFFFFFF  # keep 31 bits: the same in every language
    return h


class ChainedHashMap:
    """A map from words to counts.

    An entry stores the word's hash code as its key and the count as its value. The word
    itself is only the label shown on screen, so entries are compared by hash code.
    """

    def __init__(self, t: Tracer, buckets: int) -> None:
        self.t = t
        self.table = t.buckets("table", buckets)
        self.count = 0

    def _find_bucket(self, word: str, code: int) -> int:
        """Reduce the hash code to a bucket number and go to that bucket."""
        bucket = code % self.table.count()
        self.t.set("hash", f"{word}: {code} mod {self.table.count()} = {bucket}")
        self.table.probe(bucket)
        return bucket

    def _position(self, bucket: int, code: int) -> int:
        """Where the entry with this hash code is in the bucket's chain, or -1."""
        for i in range(self.table.size(bucket)):
            if self.table.key(bucket, i) == code:
                return i
        return -1

    def get(self, word: str) -> int | None:
        """The count stored for a word, or None if the word has no entry."""
        code = hash_of(word)
        bucket = self._find_bucket(word, code)
        i = self._position(bucket, code)
        if i == -1:
            self.t.note(f"No entry for {word}")
            return None
        return self.table.value(bucket, i)

    def increment(self, word: str) -> int:
        """Add one to a word's count, starting a new entry at 1. Returns the new count."""
        code = hash_of(word)
        bucket = self._find_bucket(word, code)
        i = self._position(bucket, code)
        if i == -1:
            self.table.put(bucket, code, 1, label=word)
            self.count += 1
            return 1
        value = self.table.value(bucket, i) + 1
        self.table.set_value(bucket, i, value)
        return value

    def to_list(self) -> list[tuple[int, int]]:
        """Every (hash code, count) pair, bucket by bucket, untraced."""
        return [
            (self.table.peek_key(bucket, i), self.table.value(bucket, i))
            for bucket in range(self.table.count())
            for i in range(self.table.size(bucket))
        ]


def run(input: dict, t: Tracer) -> None:
    counts = ChainedHashMap(t, input["buckets"])
    for word in input["text"].split():
        counts.increment(word)
    for word in input["lookups"]:
        counts.get(word)
