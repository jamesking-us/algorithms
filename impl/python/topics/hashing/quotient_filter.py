"""A quotient filter: a compact table of hash fingerprints that answers "was this word added?"
with "definitely not" or "probably yes". Each fingerprint is split into a quotient, which picks
a slot, and a remainder, which is stored; three bits per slot say where each remainder belongs."""

from algoviz import Tracer

OCCUPIED = 0  # the rows of the table
CONTINUATION = 1
SHIFTED = 2
REMAINDER = 3


def hash_of(word: str) -> int:
    """A number computed from every letter of the word."""
    h = 0
    for letter in word:
        h = (h * 31 + ord(letter)) & 0x7FFFFFFF  # keep 31 bits: the same in every language
    return h


def fingerprint_of(word: str, bits: int) -> int:
    """The top `bits` bits of the word's hash, multiplied by a constant to mix the letters together."""
    mixed = hash_of(word) * 2654435761 % 4294967296
    return mixed >> (32 - bits)


def binary(x: int, width: int) -> str:
    """x written in `width` binary digits."""
    digits = ""
    for k in range(width - 1, -1, -1):
        digits += "1" if (x >> k) & 1 == 1 else "0"
    return digits


class QuotientFilter:
    """A set of words kept as fingerprints of q + r bits in 2^q slots.

    The top q bits of a fingerprint, its quotient, name its home slot; the slot stores only
    the low r bits, its remainder. Remainders with the same quotient sit together in a run, runs
    sit in order of quotient, and a run is pushed right when the slots it wants are taken. In each
    slot, `occupied` says some fingerprint has this slot as its home, `continuation` that the
    remainder here is not the first of its run, and `shifted` that it is not in its home slot.
    """

    def __init__(self, t: Tracer, quotient_bits: int, remainder_bits: int) -> None:
        self.t = t
        self.q = quotient_bits
        self.r = remainder_bits
        self.size = 1 << quotient_bits
        rows = ["occupied", "continuation", "shifted", "remainder"]
        self.slots = t.table("slots", rows, [str(slot) for slot in range(self.size)])
        self.count = 0
        self.marked: list[int] = []  # cells the last operation marked, as row * size + slot
        self.walked = False  # whether the last operation showed where a cluster and a run start
        t.legend("target", "Home slot")
        t.legend("path", "Run")
        t.legend("done", "Match")

    def split(self, word: str) -> tuple[int, int]:
        """The word's quotient and remainder, shown in binary."""
        fingerprint = fingerprint_of(word, self.q + self.r)
        quotient = fingerprint >> self.r
        remainder = fingerprint & ((1 << self.r) - 1)
        self.t.set(
            "fingerprint",
            f"{word}: {binary(quotient, self.q)} {binary(remainder, self.r)}, "
            f"quotient {quotient}, remainder {remainder}",
        )
        return quotient, remainder

    def _bit(self, row: int, slot: int) -> bool:
        return self.slots.get(row, slot) == 1

    def _write_bit(self, row: int, slot: int, bit: bool) -> None:
        """Set or clear one bit, writing only if it changes. A clear bit is shown empty."""
        if bit and self.slots.value(row, slot) == 0:
            self.slots.set(row, slot, 1)
        elif not bit and self.slots.value(row, slot) == 1:
            self.slots.clear(row, slot)

    def _is_empty(self, slot: int) -> bool:
        """A slot holds no remainder exactly when all three of its bits are clear."""
        return not self._bit(OCCUPIED, slot) and not self._bit(CONTINUATION, slot) and not self._bit(SHIFTED, slot)

    def _next(self, slot: int) -> int:
        return (slot + 1) % self.size

    def _run_start(self, quotient: int) -> int:
        """The slot where the run of `quotient` starts, or would start. Its occupied bit must be set.

        Walk back to the start of the cluster, the nearest slot whose remainder is not shifted.
        From there, runs come in order of quotient: skip one run for each occupied slot passed
        on the way forward to the home slot.
        """
        b = quotient
        while self._bit(SHIFTED, b):
            b = (b + self.size - 1) % self.size
        self.t.set("cluster start", b)
        s = b
        while b != quotient:
            s = self._next(s)  # skip the rest of the run that starts at s
            while self._bit(CONTINUATION, s):
                s = self._next(s)
            b = self._next(b)  # and go on to the next home slot that has a run
            while not self._bit(OCCUPIED, b):
                b = self._next(b)
        self.t.set("run start", s)
        self.walked = True
        return s

    def might_contain(self, word: str) -> bool:
        """False means the word was never added. True means it probably was."""
        self._clear_marks()
        quotient, remainder = self.split(word)
        self._mark(OCCUPIED, quotient, "target")
        if not self._bit(OCCUPIED, quotient):
            self.t.note(f"{word}: definitely not added, because no fingerprint has slot {quotient} as its home")
            return False
        s = self._run_start(quotient)
        while True:
            self._mark(REMAINDER, s, "path")
            if self.slots.get(REMAINDER, s) == remainder:
                self._mark(REMAINDER, s, "done")
                self.t.note(f"{word}: probably added, because its run holds remainder {remainder}")
                return True
            s = self._next(s)
            if not self._bit(CONTINUATION, s):
                break
        self.t.note(f"{word}: definitely not added, because its run has no remainder {remainder}")
        return False

    def add(self, word: str) -> bool:
        """Store the word's fingerprint. Returns False if it is already there or no slot is free."""
        self._clear_marks()
        quotient, remainder = self.split(word)
        self._mark(OCCUPIED, quotient, "target")
        if self.count == self.size:
            self.t.note("Every slot is taken: the filter is full")
            return False
        if self._is_empty(quotient):
            self.slots.set(REMAINDER, quotient, remainder)
            self._write_bit(OCCUPIED, quotient, True)
            self.count += 1
            self.t.note(f"Slot {quotient} is empty: the remainder goes straight into its home")
            return True
        has_run = self._bit(OCCUPIED, quotient)
        self._write_bit(OCCUPIED, quotient, True)  # set first, so the walk below stops at this slot
        s = self._run_start(quotient)
        if has_run:
            self.t.note(f"Slot {quotient} already has a run, starting at slot {s}: the remainder joins its end")
            # Look along the run for the remainder, and add it after the run's last remainder.
            while True:
                self._mark(REMAINDER, s, "path")
                if self.slots.get(REMAINDER, s) == remainder:
                    self.t.note(f"Remainder {remainder} is already in the run: nothing to add")
                    return False
                s = self._next(s)
                if not self._bit(CONTINUATION, s):
                    break
        else:
            self.t.note(f"Slot {quotient} gets a new run, at slot {s}: after the runs of the home slots before it")
        self._insert_at(s, remainder, has_run, s != quotient)
        self.count += 1
        return True

    def _insert_at(self, s: int, remainder: int, continuation: bool, shifted: bool) -> None:
        """Put a remainder in slot s, first moving everything from s up to the next empty slot one to the right."""
        e = s
        while not self._is_empty(e):
            e = self._next(e)
        last = (e + self.size - 1) % self.size
        if last == s:
            self.t.note(f"Make room: move the remainder in slot {s} one slot right")
        elif e != s:
            self.t.note(f"Make room: move the remainders in slots {s} to {last} one slot right")
        j = e
        while j != s:
            i = (j + self.size - 1) % self.size
            moved = self.slots.get(REMAINDER, i)
            self.slots.set(REMAINDER, j, moved)
            self._write_bit(CONTINUATION, j, self.slots.value(CONTINUATION, i) == 1)
            self._write_bit(SHIFTED, j, True)  # one slot further from its home than before
            j = i
        self.slots.set(REMAINDER, s, remainder)
        self._write_bit(CONTINUATION, s, continuation)
        self._write_bit(SHIFTED, s, shifted)

    def _mark(self, row: int, slot: int, state: str) -> None:
        self.slots.mark(row, slot, state)
        cell = row * self.size + slot
        if cell not in self.marked:
            self.marked.append(cell)

    def _clear_marks(self) -> None:
        """Clear what the last operation marked and showed."""
        for cell in self.marked:
            self.slots.mark(cell // self.size, cell % self.size, "idle")
        self.marked = []
        if self.walked:
            self.t.set("cluster start", None)
            self.t.set("run start", None)
            self.walked = False

    def fingerprints(self) -> list[int]:
        """Every stored fingerprint, quotient and remainder joined again, in slot order from a cluster start. Untraced."""
        found = []
        start = 0
        while start < self.size and self.slots.value(SHIFTED, start) == 1:
            start += 1
        if self.count == 0 or start == self.size:
            return found
        quotient = -1
        for k in range(self.size):
            slot = (start + k) % self.size
            filled = (
                self.slots.value(OCCUPIED, slot) + self.slots.value(CONTINUATION, slot) + self.slots.value(SHIFTED, slot)
            ) > 0
            if not filled:
                continue
            if self.slots.value(CONTINUATION, slot) == 0:  # a new run: the next home slot with a run
                quotient = (quotient + 1) % self.size if quotient != -1 else slot
                while self.slots.value(OCCUPIED, quotient) == 0:
                    quotient = (quotient + 1) % self.size
            found.append((quotient << self.r) | self.slots.value(REMAINDER, slot))
        return found


def run(input: dict, t: Tracer) -> None:
    words = QuotientFilter(t, input["quotient_bits"], input["remainder_bits"])
    added: list[str] = []
    width = input["quotient_bits"] + input["remainder_bits"]
    for name, word in input["operations"]:
        if name == "add":
            words.add(word)
            added.append(word)
        elif name == "query":
            if words.might_contain(word) and word not in added:
                twin = next(other for other in added if fingerprint_of(other, width) == fingerprint_of(word, width))
                t.note(f"A false positive: {word} was never added, but {twin} has the same fingerprint")
