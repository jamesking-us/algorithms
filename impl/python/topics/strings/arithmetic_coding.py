"""Arithmetic coding: narrow an interval once per symbol, in proportion to its probability; the bits name a point inside it.

This is the integer coder of Witten, Neal and Cleary with 8-bit code values. Whenever the
interval lies in one half of the code values, the leading bit of every number in it is
known: that bit is sent and the interval is doubled, so it never gets too narrow to split.
"""

from algoviz import TracedGrid, TracedPlane, TracedText, Tracer

BITS = 8
WHOLE = 1 << BITS  # code values run from 0 to 255
HALF = WHOLE // 2
QUARTER = WHOLE // 4
FROM, TO = 0, 1  # the rows of the model: each symbol owns the counts from..to-1 of the total
LINE, SPLIT, LABELS = 3.0, 2.0, 1.3  # heights in the picture of the number line


def build_model(symbols: str, counts: list[int], t: Tracer) -> TracedGrid:
    """A table of where each symbol's share of the counts starts and ends."""
    model = t.table("model", ["from", "to"], list(symbols))
    below = 0
    for column in range(len(symbols)):
        model.set(FROM, column, below)
        below += counts[column]
        model.set(TO, column, below)
    return model


class Interval:
    """The interval of code values low..high that every number still possible lies in, drawn on a number line."""

    def __init__(self, symbols: str, model: TracedGrid, t: Tracer) -> None:
        self.symbols = symbols
        self.model = model
        self.total = model.value(TO, len(symbols) - 1)
        self.t = t
        self.line: TracedPlane = t.plane("number line", {"x_min": 0, "x_max": WHOLE, "y_min": 0, "y_max": 4, "x_label": "code value"})
        for name, x in (("quarter", QUARTER), ("half", HALF), ("three quarters", HALF + QUARTER)):
            self.line.path(name, [(x, 0.0), (x, 4.0)], state="rejected")
            self.line.add(x, 0.4, str(x))
        self.low = 0
        self.high = WHOLE - 1
        self.reset()

    def reset(self) -> None:
        """Start again from the whole range of code values."""
        self.low = 0
        self.high = WHOLE - 1
        self.show()

    def show(self) -> None:
        """Draw the interval as a bar from low to high + 1, and show its ends."""
        bar = [(self.low, LINE - 0.2), (self.high + 1, LINE - 0.2), (self.high + 1, LINE + 0.2), (self.low, LINE + 0.2)]
        self.line.path("interval", bar, closed=True, state="active")
        self.t.set("interval", f"{self.low}..{self.high}")

    def boundary(self, count: int) -> int:
        """Where the given number of counts ends within the interval, rounded down."""
        return self.low + (self.high - self.low + 1) * count // self.total

    def narrow(self, column: int) -> None:
        """Keep the part of the interval that belongs to the symbol in the given column of the model."""
        # Show how the interval divides among the symbols, each in proportion to its count.
        comb: list[tuple[float, float]] = [(self.low, SPLIT + 0.4)]
        labels: list[int] = []
        for k in range(len(self.symbols)):
            left = self.boundary(self.model.value(FROM, k))
            right = self.boundary(self.model.value(TO, k))
            comb += [(left, SPLIT), (right, SPLIT), (right, SPLIT + 0.4), (right, SPLIT)]
            labels.append(self.line.add((left + right) / 2, LABELS, self.symbols[k]))
        self.line.path("split", comb)
        self.line.mark(labels[column], "path")
        start = self.model.get(FROM, column)
        end = self.model.get(TO, column)
        high = self.boundary(end) - 1
        self.low = self.boundary(start)
        self.high = high
        self.show()
        self.line.path("split", [])
        self.line.remove_all(labels)


def encode(message: TracedText, interval: Interval, bits: TracedText, t: Tracer) -> str:
    """Narrow the interval for each symbol of the message; send a bit each time it falls in one half."""
    pending = 0  # bits whose value is not known yet: each will be the opposite of the next bit sent

    def send(bit: int) -> None:
        nonlocal pending
        bits.append(str(bit) + str(1 - bit) * pending)
        if pending > 0:
            pending = 0
            t.set("pending", pending)

    for i in range(message.size()):
        ch = message.get(i)
        interval.narrow(interval.symbols.index(ch))
        message.mark(i, "done")
        while True:
            if interval.high < HALF:
                send(0)  # every number in the interval starts with 0
            elif interval.low >= HALF:
                send(1)  # every number in the interval starts with 1
                interval.low -= HALF
                interval.high -= HALF
            elif interval.low >= QUARTER and interval.high < HALF + QUARTER:
                # Astride the middle, and narrow: the first bit is not known yet, but the
                # second will be its opposite. Zoom in on the middle half and remember that.
                pending += 1
                t.set("pending", pending)
                interval.low -= QUARTER
                interval.high -= QUARTER
            else:
                break
            interval.low = 2 * interval.low
            interval.high = 2 * interval.high + 1
            interval.show()
    # Two more bits pick a quarter that lies inside the interval, whatever bits come after them.
    pending += 1
    send(0 if interval.low < QUARTER else 1)
    return bits.to_string()


def decode(bits: TracedText, interval: Interval, decoded: TracedText, t: Tracer) -> str:
    """Follow the encoder's intervals, choosing at each step the symbol whose part contains the received value."""
    position = 0  # the next bit to read; past the end, the bits are taken to be 0

    def next_bit() -> int:
        nonlocal position
        bit = 0
        if position < bits.size():
            bit = int(bits.get(position))
        position += 1
        return bit

    value = 0
    for _ in range(BITS):
        value = 2 * value + next_bit()
    point = interval.line.add(value, LINE, "value", "diamond")
    end = interval.symbols[-1]
    while True:
        # Which share of the counts does the value fall in? The same rounding as the encoder's.
        scaled = ((value - interval.low + 1) * interval.total - 1) // (interval.high - interval.low + 1)
        t.set("scaled", scaled)
        column = 0
        while interval.model.get(TO, column) <= scaled:
            column += 1
        interval.narrow(column)
        decoded.append(interval.symbols[column])
        if interval.symbols[column] == end:
            break
        while True:
            if interval.high < HALF:
                pass  # the lower half: nothing to take away before doubling
            elif interval.low >= HALF:
                interval.low -= HALF
                interval.high -= HALF
                value -= HALF
            elif interval.low >= QUARTER and interval.high < HALF + QUARTER:
                interval.low -= QUARTER
                interval.high -= QUARTER
                value -= QUARTER
            else:
                break
            interval.low = 2 * interval.low
            interval.high = 2 * interval.high + 1
            value = 2 * value + next_bit()
            interval.show()
            interval.line.move(point, value, LINE)
    t.set("scaled", None)
    t.note(f"{end} marks the end of the message: the decoder stops")
    return decoded.to_string()


def run(input: dict, t: Tracer) -> None:
    symbols = input["symbols"]  # the last one marks the end of the message
    t.legend("done", "Encoded")
    t.legend("path", "Chosen symbol")
    model = build_model(symbols, input["counts"], t)
    message = t.text("message", input["message"])
    bits = t.text("bits", "")
    interval = Interval(symbols, model, t)
    encode(message, interval, bits, t)
    t.note(f"{message.size()} symbols became {bits.size()} bits")
    interval.reset()
    decoded = t.text("decoded", "")
    decode(bits, interval, decoded, t)
