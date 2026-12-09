"""MinHash: estimate how alike two documents are from a short signature of each. For every
hash function a signature keeps the smallest hash of the document's shingles, and two
documents agree on it with probability equal to their Jaccard similarity."""

from algoviz import Tracer

PRIME = 1009  # hash values run from 0 to 1008
NAMES = "ABCDEFGH"


def shingle_code(text: str) -> int:
    """A distinct number for every shingle: its characters as digits in base 128."""
    code = 0
    for letter in text:
        code = code * 128 + ord(letter)
    return code


def hash_value(row: int, code: int) -> int:
    """Hash function number `row`: (a * code + b) mod 1009, with a and b fixed by a formula."""
    a = 211 * (row + 1) % PRIME
    b = (97 * (row + 1) + 13) % PRIME
    return (a * code + b) % PRIME


def shingle_set(text: str, width: int) -> list[str]:
    """Every run of `width` consecutive characters, each once, in order of first appearance."""
    found: list[str] = []
    for start in range(len(text) - width + 1):
        shingle = text[start : start + width]
        if shingle not in found:
            found.append(shingle)
    return found


def jaccard(first: str, second: str, width: int) -> tuple[int, int]:
    """The exact Jaccard similarity of two documents' shingle sets, as (shared, together)."""
    a = shingle_set(first, width)
    b = shingle_set(second, width)
    shared = sum(1 for shingle in a if shingle in b)
    return shared, len(a) + len(b) - shared


def percent(numerator: int, denominator: int) -> int:
    """numerator / denominator as a whole percentage, rounded half up, in integer arithmetic."""
    return (200 * numerator + denominator) // (2 * denominator)


class MinHash:
    """Signatures of several documents: column d of the table is the signature of document d."""

    def __init__(self, t: Tracer, documents: list[str], width: int, hashes: int) -> None:
        self.t = t
        self.width = width
        self.hashes = hashes
        self.texts = [t.text(f"document {NAMES[d]}", documents[d]) for d in range(len(documents))]
        rows = [f"h{row + 1}" for row in range(hashes)]
        columns = [NAMES[d] for d in range(len(documents))]
        self.signatures = t.table("signatures", rows, columns)
        t.legend("done", "Agree")
        t.legend("rejected", "Differ")

    def sign(self, d: int) -> None:
        """Fill column d: for each hash function, the smallest hash over the document's shingles."""
        text = self.texts[d]
        for start in range(text.size() - self.width + 1):
            text.range("shingle", start, start + self.width - 1)
            shingle = text.to_string()[start : start + self.width]
            hashes = [hash_value(row, shingle_code(shingle)) for row in range(self.hashes)]
            self.t.set("hashes", f"\"{shingle}\": " + ", ".join(str(h) for h in hashes))
            for row in range(self.hashes):
                if start == 0:
                    self.signatures.set(row, d, hashes[row])
                elif hashes[row] < self.signatures.get(row, d):
                    self.signatures.set(row, d, hashes[row])
        text.range("shingle", 1, 0)

    def compare(self, first: int, second: int) -> int:
        """In how many rows the two signatures agree. Marks each pair of cells."""
        agree = 0
        for row in range(self.hashes):
            left = self.signatures.get(row, first)
            right = self.signatures.get(row, second)
            state = "done" if left == right else "rejected"
            self.signatures.mark(row, first, state)
            self.signatures.mark(row, second, state)
            if left == right:
                agree += 1
        return agree

    def clear_marks(self, first: int, second: int) -> None:
        for row in range(self.hashes):
            self.signatures.mark(row, first, "idle")
            self.signatures.mark(row, second, "idle")

    def signature(self, d: int) -> list[int]:
        """Column d, untraced."""
        return [self.signatures.value(row, d) for row in range(self.hashes)]


def run(input: dict, t: Tracer) -> None:
    documents = input["documents"]
    width = input["shingle"]
    hashes = input["hashes"]
    minhash = MinHash(t, documents, width, hashes)
    for d in range(len(documents)):
        minhash.sign(d)
    previous: tuple[int, int] | None = None
    for first in range(len(documents)):
        for second in range(first + 1, len(documents)):
            if previous is not None:
                minhash.clear_marks(previous[0], previous[1])
            agree = minhash.compare(first, second)
            shared, together = jaccard(documents[first], documents[second], width)
            pair = f"{NAMES[first]} and {NAMES[second]}"
            estimate = f"{agree}/{hashes} = {percent(agree, hashes)}%"
            truth = f"{shared}/{together} = {percent(shared, together)}%"
            t.set(pair, f"estimate {estimate}, true {truth}")
            t.note(f"{pair}: the signatures agree in {estimate} of rows; the shingle sets share {truth}")
            previous = (first, second)
