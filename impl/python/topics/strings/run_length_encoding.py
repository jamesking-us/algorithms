"""Run-length encoding: write each run of a repeated character as its length followed by the character."""

from algoviz import TracedText, Tracer


def encode(source: TracedText, encoded: TracedText) -> str:
    """Replace every run of equal characters with its length in decimal and the character.

    The text must not contain digits, or the decoder could not tell a count from a character.
    """
    n = source.size()
    start = 0  # where the current run begins
    while start < n:
        ch = source.get(start)
        length = 1
        while start + length < n and source.equal(start + length, source, start):
            length += 1
        source.range("run", start, start + length - 1)
        encoded.append(str(length) + ch)
        for i in range(start, start + length):
            source.mark(i, "done")
        start += length
    if n > 0:
        source.range("run", 0, -1)
    return encoded.to_string()


def decode(encoded: TracedText, decoded: TracedText, t: Tracer) -> str:
    """Read a count, digit by digit, then the character it applies to, and write the run out again."""
    count = 0
    token = 0  # where the current count begins
    for k in range(encoded.size()):
        ch = encoded.get(k)
        if "0" <= ch <= "9":
            count = count * 10 + (ord(ch) - ord("0"))
            t.set("count", count)
        else:
            encoded.range("token", token, k)
            decoded.append(ch * count)
            count = 0
            token = k + 1
    if encoded.size() > 0:
        encoded.range("token", 0, -1)
    return decoded.to_string()


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Encoded")
    source = t.text("input", input["text"])
    encoded = t.text("encoded", "")
    encode(source, encoded)
    decoded = t.text("decoded", "")
    decode(encoded, decoded, t)
    t.set("count", None)
    t.note(f"{source.size()} characters became {encoded.size()}")
