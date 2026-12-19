"""Asymmetric numeral systems (rANS): the whole message lives in one integer, the state. Coding a
symbol of frequency f out of a total M multiplies the state by about M / f, so it gains about
log2(M / f) bits; renormalising shifts low bits out to a stream so the state stays small.

The encoder works through the message backwards and the decoder pops the symbols off forwards,
reading the shifted-out bits back in the opposite order, like a stack. Everything is integer
arithmetic: frequencies out of a small total, a state below 2 * LOWER.
"""

from algoviz import TracedGrid, TracedText, Tracer, fmath

FREQ, START, HUFFMAN = 0, 1, 2  # the rows of the model
SCALE = 2  # the state is kept in [LOWER, 2 * LOWER) with LOWER = SCALE * total


def binary(value: int) -> str:
    """The value in binary digits, most significant first."""
    digits = ""
    while value > 0:
        digits = str(value % 2) + digits
        value //= 2
    return digits if digits != "" else "0"


def huffman_lengths(freqs: list[int]) -> list[int]:
    """The code length of each symbol in a Huffman code for these frequencies, for comparison.

    Merge the two lightest groups until one is left; every merge adds a bit to each symbol in
    them. Ties go to the group that comes first.
    """
    groups = [[s] for s in range(len(freqs))]
    weights = list(freqs)
    lengths = [0] * len(freqs)
    while len(groups) > 1:
        a = 0
        for g in range(1, len(groups)):
            if weights[g] < weights[a]:
                a = g
        b = 1 if a == 0 else 0
        for g in range(len(groups)):
            if g != a and weights[g] < weights[b]:
                b = g
        first, second = min(a, b), max(a, b)
        for s in groups[a] + groups[b]:
            lengths[s] += 1
        groups[first] = groups[first] + groups[second]
        weights[first] += weights[second]
        del groups[second]
        del weights[second]
    return [max(length, 1) for length in lengths]


def build_model(symbols: str, freqs: list[int], t: Tracer) -> TracedGrid:
    """Each symbol's frequency, where its slots start, and its Huffman code length."""
    model = t.table("model", ["freq", "start", "Huffman bits"], list(symbols))
    lengths = huffman_lengths(freqs)
    below = 0
    for column in range(len(symbols)):
        model.set(FREQ, column, freqs[column])
        model.set(START, column, below)
        model.set(HUFFMAN, column, lengths[column])
        below += freqs[column]
    return model


def encode(message: TracedText, symbols: str, model: TracedGrid, total: int, slots: TracedText,
           state: TracedText, bits: TracedText, t: Tracer) -> int:
    """Push the symbols onto the state, last symbol first. Returns the final state."""
    lower = SCALE * total
    x = lower
    for i in range(message.size() - 1, -1, -1):
        column = symbols.index(message.get(i))
        f = model.get(FREQ, column)
        start = model.get(START, column)
        # Renormalise: shift bits out until coding the symbol will land in [lower, 2 * lower).
        while x >= 2 * SCALE * f:
            bit = x % 2
            x //= 2
            state.remove(state.size() - 1)
            bits.append(str(bit))
        # The symbol's x-th slot: x // f full rounds of the total, then slot x % f of its own.
        x = (x // f) * total + start + x % f
        state.splice(0, state.size(), binary(x))
        slots.pointer("slot", x % total)
        t.set("state", x)
        message.mark(i, "done")
    return x


def decode(x: int, count: int, symbols: str, model: TracedGrid, total: int, slots: TracedText,
           state: TracedText, bits: TracedText, decoded: TracedText, t: Tracer) -> int:
    """Pop the symbols off the state, first symbol first, reading bits back in from the end of the stream."""
    lower = SCALE * total
    for _ in range(count):
        slot = x % total
        slots.pointer("slot", slot)
        symbol = slots.get(slot)  # the slot says which symbol was pushed last
        column = symbols.index(symbol)
        f = model.get(FREQ, column)
        start = model.get(START, column)
        x = f * (x // total) + slot - start
        state.splice(0, state.size(), binary(x))
        decoded.append(symbol)
        while x < lower:
            bit = int(bits.peek(bits.size() - 1))
            bits.remove(bits.size() - 1)
            x = 2 * x + bit
            state.append(str(bit))
        t.set("state", x)
    return x


def decimal(value: float) -> str:
    """The number to two decimal places, written the same way in every language."""
    hundredths = int(value * 100.0 + 0.5)
    return f"{hundredths // 100}.{hundredths % 100 // 10}{hundredths % 10}"


def run(input: dict, t: Tracer) -> None:
    symbols = input["symbols"]
    freqs = input["freqs"]
    t.legend("done", "Coded")
    model = build_model(symbols, freqs, t)
    total = sum(freqs)
    slots = t.text("slots", "".join(symbols[s] * freqs[s] for s in range(len(symbols))))
    message = t.text("message", input["message"])
    state = t.text("state", binary(SCALE * total))
    bits = t.text("bits", "")
    t.set("state", SCALE * total)
    x = encode(message, symbols, model, total, slots, state, bits, t)

    # Sizes: the bits shifted out, plus the final state without its leading 1, which is always there.
    state_bits = len(binary(SCALE * total)) - 1
    ans = bits.size() + state_bits
    huffman = 0
    entropy = 0.0
    for ch in message.to_string():
        column = symbols.index(ch)
        huffman += model.value(HUFFMAN, column)
        entropy += (fmath.log(total) - fmath.log(freqs[column])) / fmath.log(2.0)
    t.set("rANS bits", ans)
    t.set("Huffman bits", huffman)
    t.set("entropy", decimal(entropy))
    t.note(f"{message.size()} symbols: {bits.size()} bits shifted out and {state_bits} for the state, "
           f"{ans} in all; Huffman needs {huffman}, the entropy is {decimal(entropy)}")

    decoded = t.text("decoded", "")
    x = decode(x, message.size(), symbols, model, total, slots, state, bits, decoded, t)
    t.note(f"The state is back at {x}, where encoding began, and every bit has been read back")
