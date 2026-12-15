"""Secret scanning by entropy: split each line into tokens and look for the ones that could be a key or
a password. Two rules flag a token: it starts with a prefix that known kinds of key carry, or it is long
and its characters are spread so evenly (high Shannon entropy per character) that it looks random.
English words and identifiers repeat a few letters; random keys do not."""

from algoviz import Tracer, fmath

LN2 = 0.6931471805599453
SEPARATORS = " \t=:,;\"'()[]{}<>"  # what ends a token
LENGTH, DISTINCT, ENTROPY, PREFIX, FLAGGED = 0, 1, 2, 3, 4  # the columns of the table


def entropy(token: str) -> float:
    """Shannon entropy in bits per character: the sum over the distinct characters of -p * log2(p),
    where p is the share of the token's characters that are that one."""
    counts = [0] * 128
    for ch in token:
        counts[ord(ch)] += 1
    bits = 0.0
    for code in range(128):
        if counts[code] > 0:
            p = counts[code] / len(token)
            bits -= p * (fmath.log(p) / LN2)
    return bits


def distinct(token: str) -> int:
    """How many different characters the token uses."""
    seen = [False] * 128
    count = 0
    for ch in token:
        if not seen[ord(ch)]:
            seen[ord(ch)] = True
            count += 1
    return count


def tokens(line: str) -> list[tuple[int, int]]:
    """The tokens of a line as (start, end) positions, end exclusive."""
    found = []
    start = -1
    for i in range(len(line) + 1):
        if i < len(line) and line[i] not in SEPARATORS:
            if start < 0:
                start = i
        elif start >= 0:
            found.append((start, i))
            start = -1
    return found


class Scanner:
    def __init__(self, first_line: str, prefixes: list[str], min_length: int, threshold: float, t: Tracer) -> None:
        self.prefixes = prefixes
        self.min_length = min_length  # shorter tokens are not looked at
        self.threshold = threshold  # bits per character at which a long token is flagged
        self.t = t
        self.view = t.text("line", first_line)
        self.table = t.table("candidates", [], ["length", "distinct", "entropy", "prefix", "flagged"])
        self.flagged: list[str] = []

    def scan_line(self, number: int, line: str) -> None:
        """Show the line, step through its tokens, and judge each one long enough to be a secret."""
        self.t.set("line number", number)
        if number > 1:
            self.view.splice(0, self.view.size(), line)
        for start, end in tokens(line):
            token = line[start:end]
            self.view.range("token", start, end - 1)
            if len(token) < self.min_length:
                continue
            row = self.table.add_row(token if len(token) <= 10 else token[:8] + "..")
            bits = entropy(token)
            self.table.set(row, LENGTH, len(token))
            self.table.set(row, DISTINCT, distinct(token))
            self.table.set_real(row, ENTROPY, bits)
            reason = self.judge(token, bits)
            self.table.set_text(row, PREFIX, "yes" if reason == "prefix" else "no")
            if reason == "pass":
                self.table.set_text(row, FLAGGED, "no")
                self.table.mark(row, FLAGGED, "done")
            else:
                self.table.set_text(row, FLAGGED, "yes")
                self.table.mark(row, FLAGGED, "rejected")
                for i in range(start, end):
                    self.view.mark(i, "rejected")
                self.flagged.append(token)
                self.t.set("flagged", len(self.flagged))
        self.view.range("token", 0, -1)

    def judge(self, token: str, bits: float) -> str:
        """Why the token is flagged ("prefix" or "entropy"), or "pass"."""
        for prefix in self.prefixes:
            if token.startswith(prefix):
                return "prefix"
        if bits >= self.threshold:
            return "entropy"
        return "pass"


def run(input: dict, t: Tracer) -> None:
    t.legend("rejected", "Flagged")
    t.legend("done", "Passed")
    scanner = Scanner(input["lines"][0], input["prefixes"], input["min_length"], input["threshold"], t)
    t.set("flagged", 0)
    for number, line in enumerate(input["lines"]):
        scanner.scan_line(number + 1, line)
    count = len(scanner.flagged)
    if count == 0:
        t.note("Nothing is flagged: the commit goes through")
    elif count == 1:
        t.note("1 token is flagged: the commit is stopped until someone looks at it")
    else:
        t.note(f"{count} tokens are flagged: the commit is stopped until someone looks at them")
