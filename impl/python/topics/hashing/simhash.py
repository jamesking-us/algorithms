"""SimHash: a short fingerprint of a document in which similar documents get fingerprints that
differ in few bits. Every word votes on every bit, by its hash and its weight, and the sign of
each total is the bit."""

from algoviz import Tracer

NAMES = "ABCDEFGH"


def hash_of(word: str) -> int:
    """A number computed from every letter of the word."""
    h = 0
    for letter in word:
        h = (h * 31 + ord(letter)) & 0x7FFFFFFF  # keep 31 bits: the same in every language
    return h


def word_hash(word: str, bits: int) -> int:
    """The word's hash cut to `bits` bits: the top bits after multiplying by a constant to mix the letters."""
    mixed = hash_of(word) * 2654435761 % 4294967296
    return mixed >> (32 - bits)


def binary(x: int, width: int) -> str:
    """x written in `width` binary digits."""
    digits = ""
    for k in range(width - 1, -1, -1):
        digits += "1" if (x >> k) & 1 == 1 else "0"
    return digits


def features(document: str) -> list[tuple[str, int, int]]:
    """Each different word of the document, where it first appears, and how often it appears: its weight."""
    found: list[tuple[str, int, int]] = []
    start = 0
    for word in document.split(" "):
        if word != "":
            seen = False
            for k in range(len(found)):
                if found[k][0] == word:
                    found[k] = (word, found[k][1], found[k][2] + 1)
                    seen = True
            if not seen:
                found.append((word, start, 1))
        start += len(word) + 1
    return found


class SimHash:
    """Fingerprints of several documents. Each has two rows in the table: the running total
    for every bit, and the fingerprint read off from the signs. Column c is bit bits - 1 - c,
    so a row reads like the binary number."""

    def __init__(self, t: Tracer, documents: list[str], bits: int) -> None:
        self.t = t
        self.bits = bits
        self.texts = [t.text(f"document {NAMES[d]}", documents[d]) for d in range(len(documents))]
        rows = []
        for d in range(len(documents)):
            rows.append(f"{NAMES[d]} totals")
            rows.append(NAMES[d])
        self.table = t.table("bits", rows, [str(bit) for bit in range(bits - 1, -1, -1)])
        t.legend("rejected", "Differ")

    def fingerprint(self, d: int) -> int:
        """Add up the words' votes on every bit, then keep the bits whose total is positive."""
        text = self.texts[d]
        totals = 2 * d
        first = True
        for word, start, weight in features(text.to_string()):
            text.range("word", start, start + len(word) - 1)
            h = word_hash(word, self.bits)
            self.t.set("hash", f"{word}: {binary(h, self.bits)}, weight {weight}")
            for c in range(self.bits):
                vote = weight if (h >> (self.bits - 1 - c)) & 1 == 1 else -weight
                if first:
                    self.table.set(totals, c, vote)
                else:
                    self.table.set(totals, c, self.table.value(totals, c) + vote)
            first = False
        text.range("word", 1, 0)
        self.t.set("hash", None)
        fingerprint = 0
        for c in range(self.bits):
            bit = 1 if self.table.value(totals, c) > 0 else 0
            self.table.set(totals + 1, c, bit)
            fingerprint = fingerprint * 2 + bit
        self.t.set(f"{NAMES[d]}", binary(fingerprint, self.bits))
        return fingerprint

    def distance(self, first: int, second: int) -> int:
        """The Hamming distance: in how many bits the two fingerprints differ. Marks those bits."""
        differ = 0
        for c in range(self.bits):
            a = self.table.get(2 * first + 1, c)
            b = self.table.get(2 * second + 1, c)
            if a != b:
                self.table.mark(2 * first + 1, c, "rejected")
                self.table.mark(2 * second + 1, c, "rejected")
                differ += 1
        return differ

    def clear_marks(self, first: int, second: int) -> None:
        for c in range(self.bits):
            if self.table.value(2 * first + 1, c) != self.table.value(2 * second + 1, c):
                self.table.mark(2 * first + 1, c, "idle")
                self.table.mark(2 * second + 1, c, "idle")


def run(input: dict, t: Tracer) -> None:
    documents = input["documents"]
    bits = input["bits"]
    simhash = SimHash(t, documents, bits)
    for d in range(len(documents)):
        simhash.fingerprint(d)
    previous: tuple[int, int] | None = None
    for first in range(len(documents)):
        for second in range(first + 1, len(documents)):
            if previous is not None:
                simhash.clear_marks(previous[0], previous[1])
            differ = simhash.distance(first, second)
            pair = f"{NAMES[first]} and {NAMES[second]}"
            t.set(pair, f"{differ} of {bits} bits differ")
            t.note(f"{pair}: the fingerprints differ in {differ} of {bits} bits")
            previous = (first, second)
