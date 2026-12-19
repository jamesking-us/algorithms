"""Hamming code: four data bits protected by three parity bits, so that any single flipped bit can be
found and put right. The parity bits sit at positions 1, 2 and 4; parity bit p covers every position
whose number has p in its binary form. The checks that fail on arrival add up to the position of the
flipped bit. An eighth bit, the parity of all the others, tells one flipped bit from two."""

from algoviz import Tracer

PARITY = [1, 2, 4]  # positions of the parity bits: the powers of two
DATA = [3, 5, 6, 7]  # positions of the data bits: all the others
OVERALL = 8  # position of the extra parity bit of the extended code
BINARY, SENT, RECEIVED, DECODED = range(4)  # rows of the codeword table


class Hamming:
    """One codeword on its way from sender to receiver. Positions count from 1; column c is position c + 1."""

    def __init__(self, extended: bool, t: Tracer) -> None:
        self.extended = extended
        self.t = t
        self.length = 8 if extended else 7
        labels = ["1 p1", "2 p2", "3 d1", "4 p4", "5 d2", "6 d3", "7 d4"]
        checks = ["check 1", "check 2", "check 4"]
        if extended:
            labels.append("8 p8")
            checks.append("check all")
        self.word = t.table("codeword", ["binary", "sent", "received", "decoded"], labels)
        self.checks = t.table("checks", checks, ["fails"])
        for position in range(1, 8):
            digits = "".join("1" if position & p else "0" for p in (4, 2, 1))
            self.word.set_text(BINARY, position - 1, digits)

    def parity(self, row: int, positions: list[int]) -> int:
        """1 if an odd number of the given positions hold a 1."""
        odd = 0
        for position in positions:
            odd ^= self.word.get(row, position - 1)
        return odd

    def encode(self, data: list[int]) -> list[int]:
        """Place the data bits, then set each parity bit so that the positions it covers hold an even number of 1s."""
        for k, position in enumerate(DATA):
            self.word.set(SENT, position - 1, data[k])
        for p in PARITY:
            covered = [position for position in range(1, 8) if position & p and position != p]
            bit = self.parity(SENT, covered)
            self.word.set(SENT, p - 1, bit)
        if self.extended:
            bit = self.parity(SENT, list(range(1, 8)))
            self.word.set(SENT, OVERALL - 1, bit)
        return [self.word.value(SENT, c) for c in range(self.length)]

    def transmit(self, flips: list[int]) -> None:
        """Copy the codeword to the receiver, flipping the bits at the given positions on the way."""
        for c in range(self.length):
            self.word.set(RECEIVED, c, self.word.value(SENT, c))
        for position in flips:
            self.word.set(RECEIVED, position - 1, 1 - self.word.value(RECEIVED, position - 1))
            self.word.mark(RECEIVED, position - 1, "target")

    def syndrome(self) -> int:
        """Run the three checks on the received word. The numbers of the checks that fail, added up."""
        total = 0
        for i, p in enumerate(PARITY):
            covered = [position for position in range(1, 8) if position & p]
            fails = self.parity(RECEIVED, covered)
            self.checks.set(i, 0, fails)
            if fails:
                self.checks.mark(i, 0, "target")
                total += p
        self.t.set("syndrome", total)
        return total

    def decode(self) -> list[int] | None:
        """The data bits the receiver settles on, or None if it can tell that it cannot correct the word."""
        syndrome = self.syndrome()
        wrong = syndrome  # the position the decoder will flip back; 0 for none
        if self.extended:
            odd = self.parity(RECEIVED, list(range(1, 9)))
            self.checks.set(3, 0, odd)
            if odd:
                self.checks.mark(3, 0, "target")
                if syndrome == 0:
                    wrong = OVERALL  # the three checks pass: the extra parity bit itself was hit
            elif syndrome != 0:
                self.t.note(f"The checks point at position {syndrome}, but the parity of all eight bits is even: "
                            "two bits were flipped. Detected, not corrected")
                return None
        if wrong == 0:
            self.t.note("Every check passes: the word is accepted as it is")
        elif wrong == OVERALL:
            self.t.note("Only the parity of all eight bits is odd: bit 8 itself was flipped")
        else:
            failed = [str(p) for p in PARITY if syndrome & p]
            if len(failed) == 1:
                self.t.note(f"Only check {syndrome} fails: flip bit {syndrome} back")
            else:
                self.t.note(f"The failing checks add up to {' + '.join(failed)} = {syndrome}: flip bit {syndrome} back")
        for c in range(self.length):
            bit = self.word.value(RECEIVED, c)
            self.word.set(DECODED, c, 1 - bit if c == wrong - 1 else bit)
        if wrong != 0:
            self.word.mark(DECODED, wrong - 1, "done")
        return [self.word.value(DECODED, position - 1) for position in DATA]


def bits(values: list[int]) -> str:
    return "".join(str(v) for v in values)


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Flipped, or a failing check")
    t.legend("done", "Corrected")
    data = input["data"]
    flips = input["flips"]
    code = Hamming(input["extended"], t)
    t.set("data", bits(data))
    t.note("Data bits go to positions 3, 5, 6 and 7. Each parity bit makes the positions it covers hold an even number of 1s")
    code.encode(data)
    if flips:
        t.note("In transit, noise flips " + " and ".join(f"bit {p}" for p in flips))
    else:
        t.note("The word arrives as it was sent")
    code.transmit(flips)
    decoded = code.decode()
    if decoded is not None:
        t.set("decoded data", bits(decoded))
        if decoded != data:
            t.note(f"Decoded {bits(decoded)}, but {bits(data)} was sent: with two flips the checks point at a third bit, "
                   "and the decoder cannot know")
