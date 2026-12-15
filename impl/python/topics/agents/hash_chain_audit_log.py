"""Tamper-evident audit log: every record stores the hash of the record before it, and its own hash covers
that stored hash together with its content. Changing an old record changes its hash, which breaks the link
from the next record, so checking the chain from the start finds the first record that cannot be trusted.
The last hash, kept somewhere the log's writer cannot reach, vouches for the whole log."""

from algoviz import Tracer

PREVIOUS, CONTENT, HASH = 0, 1, 2  # the columns of the log
GENESIS = 0  # what the first record stores as its previous hash


def fnv1a(text: str) -> int:
    """32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits."""
    h = 2166136261
    for ch in text:
        h ^= ord(ch)
        h = (h * 16777619) % 4294967296
    return h


def fold16(h: int) -> int:
    """Fold a 32-bit hash to 16 bits by xoring its two halves, so that it fits in a cell of the table."""
    return (h >> 16) ^ (h % 65536)


def hex4(h: int) -> str:
    """A 16-bit hash as four hexadecimal digits."""
    digits = "0123456789abcdef"
    out = ""
    for shift in range(12, -4, -4):
        out += digits[(h >> shift) % 16]
    return out


def record_hash(previous: int, content: str) -> int:
    """A record's hash covers the previous record's hash and its own content."""
    return fold16(fnv1a(hex4(previous) + "|" + content))


class AuditLog:
    def __init__(self, t: Tracer) -> None:
        self.table = t.table("log", [], ["previous hash", "record", "hash"])  # grows a row per record
        self.previous: list[int] = []  # what each row stores, column by column
        self.content: list[str] = []
        self.hash: list[int] = []

    def append(self, content: str) -> int:
        """Add a record that points back at the current last record. Return the new head hash."""
        previous = self.hash[-1] if self.hash else GENESIS
        h = record_hash(previous, content)
        row = self.table.add_row(str(len(self.hash) + 1))
        self.table.set_text(row, PREVIOUS, hex4(previous))
        self.table.set_text(row, CONTENT, content)
        self.table.set_text(row, HASH, hex4(h))
        self.previous.append(previous)
        self.content.append(content)
        self.hash.append(h)
        return h

    def tamper(self, row: int, content: str, rehash: int) -> None:
        """Someone with write access changes the content of one record, and then recomputes the hashes of
        `rehash` records from there on, to cover the change."""
        self.content[row] = content
        self.table.set_text(row, CONTENT, content)
        self.table.mark(row, CONTENT, "pivot")
        for r in range(row, min(row + rehash, len(self.hash))):
            if r > row:
                self.previous[r] = self.hash[r - 1]
                self.table.set_text(r, PREVIOUS, hex4(self.previous[r]))
                self.table.mark(r, PREVIOUS, "pivot")
            self.hash[r] = record_hash(self.previous[r], self.content[r])
            self.table.set_text(r, HASH, hex4(self.hash[r]))
            self.table.mark(r, HASH, "pivot")

    def verify(self, t: Tracer) -> int:
        """Walk the chain from the first record. Return the row of the first record that cannot be trusted,
        or the number of records if the chain is whole."""
        expected = GENESIS  # the hash the next record must point back to
        for row in range(len(self.hash)):
            self.table.mark(row, PREVIOUS, "active")
            if self.previous[row] != expected:
                t.note(f"Record {row + 1} points back at {hex4(self.previous[row])}, but record {row} now "
                       f"hashes to {hex4(expected)}: record {row} was changed after record {row + 1} was written")
                return self.distrust(row - 1)
            self.table.mark(row, HASH, "active")
            computed = record_hash(self.previous[row], self.content[row])
            if computed != self.hash[row]:
                t.note(f"Record {row + 1} hashes to {hex4(computed)}, not the {hex4(self.hash[row])} stored "
                       "with it: its content was changed")
                return self.distrust(row)
            for column in (PREVIOUS, CONTENT, HASH):
                self.table.mark(row, column, "done")
            expected = self.hash[row]
        return len(self.hash)

    def distrust(self, first: int) -> int:
        """Nothing from the first bad record on can be trusted."""
        for row in range(first, len(self.hash)):
            for column in (PREVIOUS, CONTENT, HASH):
                self.table.mark(row, column, "rejected")
        return first


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Verified")
    t.legend("rejected", "Not trusted")
    t.legend("pivot", "Changed")
    log = AuditLog(t)
    head = GENESIS
    for content in input["records"]:
        head = log.append(content)
    t.set("head hash, kept elsewhere", hex4(head))
    records = len(input["records"])
    changed = records  # the row that was changed, if any
    if "tamper" in input:
        change = input["tamper"]
        changed = change["row"]
        log.tamper(changed, change["content"], change["rehash"])
    good = log.verify(t)
    if good < records and good > changed:
        t.note(f"The chain breaks at record {good + 1}, but the change was made in record {changed + 1}: "
               "recomputing the hashes after it moved the break later and did not remove it")
    elif good == 0:
        t.note(f"The first record was changed, so none of the {records} records can be trusted")
    elif good < records:
        t.note(f"Records 1 to {good} are intact; records {good + 1} to {records} cannot be trusted")
    elif log.hash[-1] != head:
        t.set("head hash now", hex4(log.hash[-1]))
        log.table.mark(records - 1, HASH, "rejected")
        t.note(f"Every link checks out, but the last hash is {hex4(log.hash[-1])}, not the {hex4(head)} kept "
               "elsewhere: the chain was rewritten from the change to the end")
    else:
        t.note(f"All {records} records verify, and the last hash matches the copy kept elsewhere")
